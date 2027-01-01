// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/gpu_sprite_state.h"
#include "game/rgb_sprite.h"
#include "game/gpu_actor_commands.h"
#include "game/ecs/voxel_rows.h"
#include "game/ecs/parallel.h"
#include "game/battle_capture.h"
#include "game/extension_raster.h"
#include "game/blit_binding.h"
#include "game/ecs/publication_view.h"
#include "game/gpu_world_frame.h"
#include "game/terrain_handoff.h"
#include "display/raster_upload_trace.h"
#include "display/vxl_benchmark.h"
#include "display/battle_hud_frame.h"
#include "display/rle_blend.h"
#include "palette_bank.h"
#include "game/ares_pcx_colors.h"
#include "game/gpu_alpha_surface.h"
#include "game/water_impacts.h"
#include "display/local_light_commands.h"
#include "display/surface_marker.h"
#include "display/game_display.h"
#include "display/lighting_controls.h"
#include "display/building_shadow.h"
#include "game/building_shadow.h"
#include "game/vector_font.h"
#include "simd/damage.h"
#include "simd/raster.h"
#include <bit>
#include <cmath>

#if defined(YR_DX11_REPLAY_CHECK)
extern bool failReplayAllocation;
#endif
#if defined(YR_DX11_PUBLICATION_CHECK)
extern bool failPublication;
#endif

namespace YR::Display {
using namespace SpriteDetail;
namespace SpriteDetail {
constinit PixelBorrows pixelBorrows;
thread_local TerrainClear tileClear, compositeClear;
PauseStorage pauseBase;

// Game thread owns the pending stream. Its borrowed planes and surfaces
// expire at ring release / Forget; publication copies data, never the queue.
thread_local Batch batch;

// Software materialization is demand driven. Keep rows only where the
// pending scene actually replays sun shadows. Epochs avoid a frame sweep.
struct SunReplay {
    struct Row {
        std::vector<unsigned> values;
        unsigned long long epoch{};
        unsigned left{};
    };
    std::vector<Row> rows;
    unsigned long long epoch=1;
    const void* target{};
    unsigned top=UINT_MAX, bottom=0, left=UINT_MAX, right=0;
    void Reset() {
        ++epoch;
        target=nullptr;
        top=left=UINT_MAX;
        bottom=right=0;
    }
    unsigned* Receiver(const void* dest,const SpriteRasterCommand& cmd,int y) noexcept
    {
        if (cmd.mode!=SceneRasterMode::ShadowSprite || !(cmd.tint>>16)) return nullptr;
        if (target!=dest) { Reset(); target=dest; }
        const unsigned j=unsigned(cmd.y+y), end=unsigned(cmd.x+cmd.width);
        if (cmd.x<0 || j>=16384 || end>16384) return nullptr;
        try {
            if (rows.size()<=j) rows.resize(j+1);
            auto& row=rows[j];
            if (row.epoch!=epoch) { row.values.clear(); row.epoch=epoch; row.left=unsigned(cmd.x); }
            row.left=(std::min)(row.left,unsigned(cmd.x));
            if (row.values.size()<end) row.values.resize(end);
            top=(std::min)(top,j);
            bottom=(std::max)(bottom,j+1);
            left=(std::min)(left,unsigned(cmd.x));
            right=(std::max)(right,end);
            return row.values.data()+cmd.x;
        } catch (const std::bad_alloc&) { return nullptr; }
    }

    bool Active(const Surface* source) const
    {
        return source && target==source && bottom && (waterCamera.enabled || prepareWorldPasses);
    }

    // Once a selection or other CPU access resolves a shadow, the colour
    // under its mask no longer matches the raw TMP. Preserve the exact
    // original and attenuation for weather as well as water. Only overlapping
    // spans enter the transient publication, never the retained TMP stream.
    void Publish_Receiver(SpriteRasterCommand& cmd, const Rect& area, PublishedScene& scene) const
    {
        if (area.X>=int(right) || area.Y>=int(bottom) ||
            area.X+cmd.width<=int(left) || area.Y+cmd.height<=int(top)) return;
        const auto first=scene.rows.size();
        for (int y=0;y<cmd.height;++y) {
            const auto j=unsigned(area.Y+y);
            if (j>=rows.size() || rows[j].epoch!=epoch) continue;
            const auto& sun=rows[j];
            const auto& row=scene.rows[cmd.firstRow+y];
            const auto start=unsigned(area.X)+row.firstColumn;
            if (!row.pixelCount || start>=sun.values.size() || start+row.pixelCount<=sun.left) continue;
            const auto n=(std::min)(std::size_t(row.pixelCount),sun.values.size()-start);
            const auto* samples=sun.values.data()+start;
            if (std::none_of(samples,samples+n,[](unsigned p) { return p>>16; })) continue;
            const auto at=scene.bytes.size();
            if (at+row.pixelCount>UINT_MAX/4) break;
            if (scene.rows.size()==first) {
                // The source rows can be shared by adjacent tiles. Clone
                // only on the first overlap, before any vector invalidation.
                scene.rows.resize(first+cmd.height);
                std::copy_n(scene.rows.data()+cmd.firstRow,cmd.height,scene.rows.data()+first);
            }
            auto& copy=scene.rows[first+y];
            scene.bytes.resize(at+copy.pixelCount);
            std::copy_n(samples,n,scene.bytes.data()+at);
            copy.leadSkip=~int(at);
        }
        if (scene.rows.size()!=first) cmd.firstRow=unsigned(first);
    }
};
thread_local SunReplay pendingSun, publishedSun;

thread_local const SpriteLockScope* lockScope = nullptr;
thread_local const SpriteCopyScope* copyScope = nullptr;
// Frame/copy writes and window presentation share the mouse mutex. Surface
// destruction can revoke the atomic identity even while a reader holds it.
PublishedScene published;
// The window takes exclusive ownership while holding the mouse mutex, then
// returns the buffers before releasing this flag. Other scene users decline
// the borrow instead of reading swapped-out vectors or waiting on the GPU.
// The polling thread only uses the mouse mutex and stays free to move.
static WorldFrameSlot worldFrame;
static std::atomic<std::uint64_t> rasterInFlight{};

// Mutable capture belongs to the producer until copied into sidebarCopy.
thread_local std::optional<SidebarHudPass> sidebarPips;
thread_local const SidebarInputScope* sidebarInput = nullptr;
thread_local ProducerCapture sidebarCapture;
thread_local bool drawingRadarHeader = false;
thread_local RadarGradientSource radarSource;
thread_local bool copyingSidebarHud = false;
thread_local bool sidebarHudUsed = false;
// The published placement is protected by the same mouse mutex as the scene.
SidebarHudCopy sidebarCopy;
// A destructor that times out cannot inspect the pass. Revoke either
// endpoint independently, even if both addresses are reused before a lock.
std::atomic<const Surface*> sidebarDestination{}, sidebarOrigin{};

// Only the four atomic identities may be inspected before the mouse
// mutex. In particular, sidebarCopy itself is protected by the lock.
static bool Published_Endpoint(const Surface* surface) noexcept
{
    return surface == published.surface.load(std::memory_order_acquire) ||
        surface == pauseBase.owner.load(std::memory_order_relaxed) ||
        surface == sidebarDestination.load(std::memory_order_relaxed) ||
        surface == sidebarOrigin.load(std::memory_order_relaxed);
}

void Retire_Publication()
{
    worldFrame.Reset();
    published.uploaded = false;
    published.changes = {};
    published.incomplete = {0, 0, 0, 0};
    published.window.active = false;
    published.surface = nullptr;
    published.bar.reset();
    published.shroud.Reset();
    published.Clear_Commands();
}

// Also used by the raw RGB565 paint path: it can be the first consumer
// after a seek or load, with no hardware SpritePresentScope beforehand.
static void Retire_Stale_View() noexcept
{
    Retire_Publication();
    sidebarCopy = {};
    sidebarDestination = nullptr;
    sidebarOrigin = nullptr;
    pauseBase.Reset();
}

void Retire_Sidebar_Endpoints()
{
    if (!sidebarCopy.pass) return;
    if (sidebarDestination.load(std::memory_order_relaxed) != sidebarCopy.target) {
        sidebarCopy = {};
    } else if (sidebarOrigin.load(std::memory_order_relaxed) != sidebarCopy.pass->target) {
        // All pixels needed by the live destination are owned by the pass.
        // Only its association with the former source must be forgotten.
        sidebarCopy.pass->target = nullptr;
    }
}

// This replaces an existing CPU copy, never an additional pass over the frame.
// Legacy clients can change arbitrary spans through borrowed pixel pointers.
// Equal rows need neither a write nor a transfer. Trim changed rows in cache lines.
template<bool terrain = false>
void Replace_Span(unsigned short* dest, const unsigned short* src, unsigned count,
    unsigned x, unsigned y, ScenePlaneDamage& dirty, ScenePlanePatches& patches,
    ScenePlaneRect* content = nullptr, bool firstKnown = false)
{
    YR::Simd::VisitChanges(dest, src, count, firstKnown, !dirty.right || dirty.patches,
        [&](unsigned left, unsigned end) {
            if constexpr (terrain) {
                if (surfaceWork) surfaceWork->blit.Add(end - left, 1);
            }
            std::memcpy(dest + left, src + left, (end - left) * sizeof(*dest));
            patches.Add(dirty, {x + left, y, x + end, y + 1});
            if (content) content->Include({x + left, y, x + end, y + 1});
        });
}

bool Acquire_Mouse_Mutex(void*& mutex, DWORD timeout)
{
    // A legacy software read/destruction during logic needs the frozen
    // vectors back. Do not wait while holding our surface acquisition.
    if (rasterInFlight.load(std::memory_order_acquire) && Game_Display_Owner())
        Cancel_Battle_Raster();
    mutex = DAT_00B78168;
    if (mutex) {
        FrameCost::Timer cost(FrameCost::MouseWait);
        const auto wait = WaitForSingleObject(mutex, timeout);
        cost.Stop();
        if (wait == WAIT_TIMEOUT) FrameCost::Add(FrameCost::MouseTimeouts);
        if (wait != WAIT_OBJECT_0 && wait != WAIT_ABANDONED) {
            mutex = nullptr;
            return false;
        }
    }
    // The async lease excludes vector access even with the mouse mutex.
    // A synchronous submit can also reenter through a recursive acquisition.
    const auto decline = [&] {
        if (mutex) ReleaseMutex(mutex);
        mutex = nullptr;
        return false;
    };
    if (rasterInFlight.load(std::memory_order_acquire) || published.publication.Detached()) return decline();
    // A timed-out destructor only revoked the identity. Drop owned state
    // before the next copy can attach the old bar to a replacement surface.
    const bool stale = !published.publication.Current();
    const bool revoked = !published.surface.load(std::memory_order_relaxed) &&
        (!published.commands.empty() || published.terrainVersions.HasIdle() || published.bar || published.incomplete.Is_Valid() ||
            published.window.active || published.chrono);
    if ((stale || revoked) && !Game_Display_Owner()) return decline();
    if (stale) Retire_Stale_View();
    else if (revoked) Retire_Publication();
    Retire_Sidebar_Endpoints();
    return true;
}

bool Contains(const Rect& outer, const Rect& inner)
{
    return outer.Is_Valid() && inner.Is_Valid() && inner.X >= outer.X && inner.Y >= outer.Y &&
        inner.Width <= outer.Width - (inner.X - outer.X) &&
        inner.Height <= outer.Height - (inner.Y - outer.Y);
}

Rect Bounds(const SpriteRasterCommand& command)
{
    return {command.x, command.y, command.width, command.height};
}

Rect Bounds_On(const PendingDraw& pending, const Surface* surface)
{
    if (surface == pending.target.surface) return Bounds(pending.command);
    const auto& mirror = batch.Mirror(pending);
    if (surface && surface == mirror.surface) {
        return mirror.Bounds(pending.command);
    }
    return {0, 0, 0, 0};
}

Rect Warp_Access(Rect bounds, const Surface& surface, unsigned phase)
{
    const int width = surface.Get_Width();
    const int right = bounds.X + bounds.Width;
    const int distance = static_cast<int>(ECS::SpriteView::MaxWarpOffset(phase, bounds.Height));
    if (right + distance <= width) {
        bounds.Width += distance;
        return bounds;
    }
    // Rows alternate offsets. Only the last occurrence of each phase can
    // reach the furthest scanline, even on a surface narrower than the offset.
    const unsigned last = phase ^ ((bounds.Height & 1) ? 0u : 3u);
    int end = right + static_cast<int>(last);
    if (bounds.Height > 1) end = (std::max)(end, right - width + static_cast<int>(last ^ 3u));
    return {0, bounds.Y, width,
        (std::min)(bounds.Height + (end - 1) / width, surface.Get_Height() - bounds.Y)};
}

// Once, when Update_Visible_Surface stops replacing the bottom band, keep
// its independent color draws for later reads and device reconstruction.
// Inspect the old commands at this transition only. Each retained row owns
// a different byte span. Copying the whole scene would retain all terrain,
// voxel and foreground payloads for the lifetime of an unchanged bar.
bool Retain_Command_Bar(std::span<const SpriteRasterCommand> world, const Rect& next)
{
    const auto& old = published.worldCopy;
    if (published.bar || world.size() > published.hudStart || published.surface != VisibleSurface ||
        next.X != old.X || next.Y != old.Y || next.Width != old.Width || next.Height >= old.Height ||
        !Contains(next, published.mapped)) return false;
    CommandBar bar;
    bar.owner = next;
    bar.resident = published.uploaded && published.changes.previousRevision;
    auto& art = bar.art;
    art.bounds = Rect(old.X, old.Y + next.Height, old.Width, old.Height - next.Height);
    if (sidebarCopy.target == published.surface && sidebarCopy.Bounds().Is_Overlapping(art.bounds)) return false;
    try {
        unsigned palette = ~0u;
        for (auto draw : world) {
            if (Contains(next, Bounds(draw))) continue;
            // Tooltips and the command panel can cover both sides of the
            // split. Only carry rows below it, in their original draw order.
            const bool constant = draw.mode == SceneRasterMode::Solid || draw.mode == SceneRasterMode::HudShade;
            const bool image = draw.mode == SceneRasterMode::HudImage;
            const bool indexed = Is_Hud_Art(draw);
            if ((!indexed && !constant && !image && draw.mode != SceneRasterMode::GlyphMask &&
                    draw.mode != SceneRasterMode::GlyphAlpha && draw.mode != SceneRasterMode::ExtensionArgb) ||
                draw.voxelSlot != SpriteRasterCommand::NoVoxel || draw.Ordered_RLE() ||
                draw.depthWrite || draw.lightStride || draw.emission ||
                draw.emissionPaletteOffset != SpriteRasterCommand::NoShade ||
                !Contains(old, Bounds(draw))) return false;
            const int skip = (std::max)(0, art.bounds.Y - draw.y);
            draw.y += skip;
            draw.height -= skip;
            if (!Contains(art.bounds, Bounds(draw))) return false;
            if (indexed && palette != draw.paletteOffset) {
                if (draw.paletteOffset + 256ull > published.tables.size()) return false;
                palette = draw.paletteOffset;
                const auto table = published.tables.begin() + palette;
                art.tables.insert(art.tables.end(), table, table + 256);
            }
            if (indexed) draw.paletteOffset = unsigned(art.tables.size() - 256);
            const std::size_t first = std::size_t(draw.firstRow) + (constant ? 0 : skip);
            const unsigned count = constant ? 1u : unsigned(draw.height);
            if (first + count > published.rows.size()) return false;
            draw.firstRow = unsigned(art.rows.size());
            for (unsigned y = 0; y < count; ++y) {
                auto row = published.rows[first + y];
                if (row.depthOffset != SpriteRasterRow::FlatDepth || (row.rleOffset & 3u)) return false;
                const auto start = row.rleOffset / 4;
                const auto words = (row.rleSize + 3ull) / 4;
                if (start + words > published.bytes.size()) return false;
                const auto data = published.bytes.begin() + start;
                row.rleOffset = unsigned(art.bytes.size() * 4);
                art.bytes.insert(art.bytes.end(), data, data + words);
                // The optional RGB888 plane follows the packed pixels by a
                // relative byte offset. Rebase only this row's companion.
                if (image && row.firstColumn) {
                    const auto high = start + std::size_t(row.firstColumn / 4);
                    if ((row.firstColumn & 3u) || (row.rleSize & 1u) ||
                        high + row.rleSize / 2 > published.bytes.size()) return false;
                    row.firstColumn = unsigned(words * 4);
                    const auto rgb = published.bytes.begin() + high;
                    art.bytes.insert(art.bytes.end(), rgb, rgb + row.rleSize / 2);
                }
                art.rows.push_back(row);
            }
            art.commands.push_back(draw);
        }
    } catch (const std::bad_alloc&) {
        return false;
    }
    if (art.commands.empty()) return false;
    Trace_Gpu_Path("command_bar", "retain", art.commands.size(), std::size_t(art.bounds.Width) * art.bounds.Height);
    published.bar.emplace(std::move(bar));
    return true;
}

bool Can_Copy_Warp(const PendingDraw& pending, const Surface& source, const Rect& sourceRect,
    const Surface& dest, const Rect& destRect)
{
    const auto bounds = Bounds_On(pending, &source);
    const auto phase = batch.rows[pending.command.firstRow].firstColumn;
    if (!Contains(sourceRect, Warp_Access(bounds, source, phase))) return false;
    const auto distance = ECS::SpriteView::MaxWarpOffset(phase, bounds.Height);
    // Only an identical horizontal mapping preserves linear row-wrap samples.
    return bounds.X + bounds.Width + static_cast<int>(distance) <= source.Get_Width()
        || (source.Get_Width() == dest.Get_Width() && sourceRect.X == destRect.X
            && dest.Stride() == dest.Get_Width() * static_cast<int>(sizeof(unsigned short)));
}


Coverage<SpriteRasterRow> Rect_Coverage(const Rect& area)
{
    return {{area.X, area.Y, area.Width, area.Height}};
}

Coverage<SpriteRasterRow> Coverage_On(const PendingDraw& pending, const Surface* surface)
{
    const auto bounds = Bounds_On(pending, surface);
    if (Is_Warp(pending.command.mode) && bounds.Is_Valid()) {
        const auto phase = batch.rows[pending.command.firstRow].firstColumn;
        return Rect_Coverage(Warp_Access(bounds, *surface, phase));
    }
    auto coverage = Rect_Coverage(bounds);
    if (Is_Terrain(pending.command.mode)) coverage.rows = batch.rows.data() + pending.command.firstRow;
    return coverage;
}


void Damage_Terrain_Base(const Surface* surface, const Rect& rect)
{
    tileClear.Damage(surface, rect);
    compositeClear.Damage(surface, rect);
    batch.sidebar.Damage(surface, rect);
    batch.visible.Damage(surface, rect);
    auto& base = batch.base;
    if (!base.Tracks(surface)) return;
    const auto area = Intersect(rect, base.copiedView);
    if (area.Is_Valid()) {
        if (base.deferred) {
            if (surface == base.tile && !base.deferred.copied) base.deferred.Edit(area);
            else base.deferred.Restore(); // Independent foreground edit or software replay.
        }
        if (surface == base.tile && base.probed) base.content.Include(Color_Box(area));
        base.patches.Add(base.damage, {unsigned(area.X), unsigned(area.Y),
            unsigned(area.X + area.Width), unsigned(area.Y + area.Height)});
    }
}

void Clear_Batch(bool keepCleanBase = false)
{
    terrainHandoff.Invalidate();
    pendingSun.Reset();
    batch.visible.source = nullptr;
    auto& base = batch.base;
    base.deferred.Restore();
    if (!keepCleanBase || base.damage.right || base.restore.Is_Valid() || base.redrawing) {
        base.tile = nullptr;
        base.expired = false;
    }
    base.redrawing = false;
    batch.terrain = {};
    batch.reusingTerrain = false;
    batch.pan = {0, 0};
    batch.chrono.reset();
    batch.Clear_Commands();
}

// No window/device access here. The publication may still belong to the
// raster worker and is retired separately under the mouse mutex. Check at
// producer boundaries, not on every queued sprite or terrain scanline.
static void Sync_Producer_World() noexcept
{
    const auto world = ECS::WorldLifetime();
    if (batch.world == world) return;
    batch.world = world;
    batch.base.deferred.Discard();
    Clear_Batch();
    batch.bloomBackgroundLost = false;
    batch.visible = {};
    batch.sidebar = {};
    tileClear = compositeClear = {};
    radarSource = {};
    sidebarPips.reset();
    sidebarInput = nullptr;
    sidebarHudUsed = false;
    Reset_Chrono();
}

bool Enabled(const char* name)
{
    char value[2]{};
    const DWORD length = GetEnvironmentVariableA(name, value, sizeof value);
    // Use the hardware path by default. Preserve the explicit software
    // reference switches for per-layer diagnostics.
    return length == 0 || (length == 1 && value[0] == '1');
}

bool Sprites_Enabled()
{
    static const bool enabled = Enabled("YR_X64_GPU_SPRITES");
    return enabled && renderBudget.useGPU;
}

bool Terrain_Enabled()
{
    static const bool enabled = Enabled("YR_X64_GPU_TERRAIN");
    return enabled && renderBudget.useGPU;
}

bool Scene_Enabled()
{
    return Sprites_Enabled() || Terrain_Enabled();
}

FILE* Trace()
{
    static const auto stream = [] {
        wchar_t path[1024]{};
        const DWORD length = GetEnvironmentVariableW(L"YR_X64_GPU_SPRITE_TRACE", path, 1024);
        FILE* file = nullptr;
        if (length && length < 1024 && _wfopen_s(&file, path, L"wt") == 0) {
            std::fputs("mode,draws,pixels,cpu_us,lit,shadow,foreground,foreground_lit,spotlight,terrain,voxel,blend,spark,glyph,indexed,solid,shroud,sidebar_pips,depth_source,depth_bounds,alpha_source,sealed_frame,sealed_color_bytes,raster_after_unlock,locked_submit_us,image_upload_bytes,image_upload_us,table_upload_bytes,table_upload_us,"
                "pid,match,frame,upload_previous,upload_action,upload_slot,upload_spare_bytes,upload_probe_us,"
                "command_upload_bytes,command_upload_us,command_upload_cycles,row_upload_bytes,row_upload_us,row_upload_cycles,"
                "image_upload_cycles,table_upload_cycles,bin_upload_bytes,bin_upload_us,bin_upload_cycles,"
                "high_table_upload_bytes,high_table_upload_us,high_table_upload_cycles,"
                "raster_switches,raster_wait_mask,command_upload_switches,command_upload_wait_mask,"
                "row_upload_switches,row_upload_wait_mask,image_upload_switches,image_upload_wait_mask,"
                "table_upload_switches,table_upload_wait_mask,bin_upload_switches,bin_upload_wait_mask,"
                "high_table_upload_switches,high_table_upload_wait_mask\n", file);
        }
        return std::unique_ptr<FILE, decltype(&std::fclose)>{file, &std::fclose};
    }();
    return stream.get();
}

unsigned Store_Bytes(const void* pixels, unsigned size)
{
    const auto offset = batch.bytes.size();
    batch.bytes.resize(offset + (size + 3u) / 4u);
    std::memcpy(batch.bytes.data() + offset, pixels, size);
    return static_cast<unsigned>(offset * sizeof(unsigned));
}

// Copy each cached type's light field once per batch when possible. Compare
// the bytes as well as the offset because the stream can rewind or compact.
static void Bind_Facade(SpriteRasterCommand& c)
{
    const auto* samples = facade.samples;
    const auto& data = samples ? samples->pairs : facade.map->gain;
    const int width = samples ? samples->width : facade.map->width;
    const int height = samples ? samples->height : facade.map->height;
    const unsigned step = samples ? 2u : 1u;
    const unsigned flag = samples ? SpriteRasterCommand::PairedLight | (samples->material << 16) |
        (facade.layer << 13) | (facade.map ? 0u : SpriteRasterCommand::MeasureOnly) : 0u;
    const int u=c.x-facade.left, v=c.y-facade.top;
    const int left=(std::max)(0,-u), top=(std::max)(0,-v);
    const int right=(std::min)(c.width,width-u), bottom=(std::min)(c.height,height-v);
    if (right<=left || bottom<=top) return;
    if ((c.width>512 || c.height>512) && (facade.map || !samples || !FacadeSamples::Fits(c.width,c.height))) return;
    if (left==0 && top==0 && right==c.width && bottom==c.height) {
        static thread_local unsigned hints[256]{};
        auto& hint=hints[(reinterpret_cast<std::uintptr_t>(&data)>>5)&255u];
        const unsigned size=unsigned(data.size());
        if (size_t(hint)+size>batch.bytes.size()*4 ||
            std::memcmp(batch.bytes.data()+hint/4,data.data(),size))
            hint=Store_Bytes(data.data(),size);
        c.lightOffset=hint+(v*width+u)*step;
        c.lightStride=flag | (width*step);
    } else {
        // Cropped SHP borders and moving attachments may exceed the atlas.
        // Unity gain, unknown height for unmeasured pixels.
        const auto first=batch.bytes.size();
        batch.bytes.resize(first+(c.width*c.height*step+3)/4,samples ? 0x00800080u : 0x80808080u);
        auto* dst=reinterpret_cast<unsigned char*>(batch.bytes.data()+first);
        for (int j=top;j<bottom;++j)
            std::memcpy(dst+(j*c.width+left)*step,data.data()+((v+j)*width+u+left)*step,(right-left)*step);
        c.lightOffset=unsigned(first*4);
        c.lightStride=flag | (c.width*step);
    }
}

// TMP diamonds often share both art and depth. Keep only a word offset into
// the current append-only stream, never an asset pointer or another copy.
// Bounds and exact bytes are checked on every hit, including after rollback,
// in-place edits, history truncation and reuse of an address in another map.
template<unsigned Bytes>
static unsigned Store_Diamond_Plane(const void* pixels)
{
    constexpr unsigned words = Bytes / sizeof(unsigned);
    static_assert(words * sizeof(unsigned) == Bytes);
    static thread_local unsigned hints[4096]{};
    const auto key = static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(pixels) >> 2);
    auto& hint = hints[(key * 2654435769u) >> 20];
    const unsigned first = hint - 1;
    if (first < batch.bytes.size() && words <= batch.bytes.size() - first &&
        std::memcmp(batch.bytes.data() + first, pixels, Bytes) == 0)
        return first * sizeof(unsigned);
    const auto offset = Store_Bytes(pixels, Bytes);
    hint = offset / sizeof(unsigned) + 1;
    return offset;
}

unsigned Store_Diamond(const void* pixels)
{
    return Store_Diamond_Plane<TerrainDiamondBytes>(pixels);
}

unsigned Store_Table(const unsigned short* values, int size, SceneColors888::Role role = SceneColors888::Role::Palette)
{
    using Role = SceneColors888::Role;
    // A low-bit-only retint can leave every RGB565 entry unchanged. Capture
    // its provenance before testing for reuse. Normal games take no lookup.
    PaletteBank888::View high{};
    if (auto* bank = PaletteBank888::Active()) {
        if (role == Role::Palette || role == Role::Emission || role == Role::Hud) high = bank->Lookup(values, size);
    } else {
        role = Role::Legacy;
    }
    // Retained rows own the table data. Addresses only narrow the candidates,
    // including when a palette was rebuilt in place between tactical passes.
    const auto key = reinterpret_cast<std::uintptr_t>(values);
    // Indices only. Recheck all identity and content after rollback, truncation
    // or clear. A collision must still find an older snapshot in the stream.
    const auto match = [&](const SpriteTables& lookup) {
        return lookup.key == key && lookup.size == size && lookup.role == role && lookup.revision == high.revision &&
            std::memcmp(lookup.values.data(), values, size * sizeof(*values)) == 0;
    };
    const auto count = batch.lookups.size();
    // A lone shade/palette pair costs less to check directly than to hash.
    if (count <= 2) {
        if (count && match(batch.lookups[0])) return batch.lookups[0].offset;
        if (count == 2 && match(batch.lookups[1])) return batch.lookups[1].offset;
    }
    static thread_local unsigned hints[512]{};
    auto& hint = hints[((key >> 9) ^ (key >> 2)) & 511];
    if (count > 2) {
        if (hint < count && match(batch.lookups[hint])) return batch.lookups[hint].offset;
        for (std::size_t i = 0; i < count; ++i) {
            const auto& lookup = batch.lookups[i];
            if (i != hint && match(lookup)) {
                hint = static_cast<unsigned>(i);
                return lookup.offset;
            }
        }
    }
    const auto offset = static_cast<unsigned>(batch.tables.size());
    batch.lookups.push_back({key, offset, size, {values, values + size}, high.revision, role});
    batch.tables.insert(batch.tables.end(), values, values + size);
    if (role != Role::Legacy) batch.indexed.Capture(batch.tables, offset, role, high.pixels);
    hint = static_cast<unsigned>(batch.lookups.size() - 1);
    return offset;
}

unsigned short* Depth_Row(unsigned short* start, int pitch, int row)
{
    auto address = DepthBuffer->Wrap_Overflow(reinterpret_cast<RasterBufferAddress>(start)
        + static_cast<RasterBufferAddress>(pitch) * row * sizeof(*start));
    return reinterpret_cast<unsigned short*>(address);
}

unsigned short* Alpha_Row(unsigned short* start, int pitch, int row)
{
    auto address = AlphaBuffer->Wrap_Overflow(reinterpret_cast<RasterBufferAddress>(start)
        + static_cast<RasterBufferAddress>(pitch) * row * sizeof(*start));
    return reinterpret_cast<unsigned short*>(address);
}

// Alpha can be edited through borrowed pointers. Validate the same live
// samples, using the high byte of eight words at once on contiguous rows.
static bool Byte_Alpha_Row(unsigned short* alpha, unsigned width)
{
    if (reinterpret_cast<RasterBufferAddress>(alpha) + width * sizeof(*alpha) > AlphaBuffer->Get_Buffer_End()) {
        for (unsigned x = 0; x < width; ++x)
            if (*Blit_Wrap_A_Buffer(alpha + x) >= 256) return false;
        return true;
    }
    unsigned x = 0;
    if (width >= 8) {
        const auto load = [&](unsigned at) {
            return _mm_loadu_si128(reinterpret_cast<const __m128i*>(alpha + at));
        };
        // The last vector stays inside the requested span even for odd widths.
        auto bits = load(width - 8);
        for (; x < width - 8; x += 8) bits = _mm_or_si128(bits, load(x));
        return _mm_movemask_epi8(_mm_cmpeq_epi16(_mm_srli_epi16(bits, 8), _mm_setzero_si128())) == 0xffff;
    }
    for (; x < width; ++x) if (alpha[x] >= 256) return false;
    return true;
}

bool Can_Queue(const SpriteDraw& submission)
{
    const auto& [draw, input, output] = submission;
    if (!batch.capturing || !output.dest || output.dest != batch.surface || !output.destPixels ||
        !output.alpha || !output.depth || !DepthBuffer || !AlphaBuffer ||
        (draw.NeedsShade() && !input.shadeTable) || (!draw.Shadow() && !input.palette) ||
        !draw.Fits(output.dest->Get_Width(), output.dest->Get_Height(), input.zShape != nullptr) ||
        draw.depthStride != DepthBuffer->Get_Buffer_Width() ||
        draw.alphaStride != AlphaBuffer->Get_Buffer_Width()) return false;
    // The mask is produced from byte sources and saturated subtraction. No CPU
    // pixel scan is necessary, but its logical origin must match the command.
    if (Shroud_Deferred()) {
        const auto& bounds = AlphaBuffer->Get_Bounds();
        // Both ring offsets and the published mask use absolute screen X.
        // A left-hand sidebar shifts the viewport, not the storage origin.
        if (!Contains({0, bounds.Y, bounds.Width, bounds.Height}, {draw.x, draw.y, draw.width, draw.height}) ||
            reinterpret_cast<RasterBufferAddress>(output.alpha) != Shroud_Offset(*AlphaBuffer,
                {draw.x, draw.y - bounds.Y}, draw.width, draw.height, true)) return false;
        return true;
    }
    // Warp checks alpha at opaque, depth-passing pixels during raster or replay.
    if (draw.NeedsShade() && !Is_Warp(draw.mode)) {
        for (int y = 0; y < draw.height; ++y) {
            if (!Byte_Alpha_Row(Alpha_Row(output.alpha, draw.alphaStride, y), draw.width)) return false;
        }
    }
    return true;
}

using VoxelPixels = std::array<std::uint8_t, Dx11VoxelRaster::Pixels>;

const std::uint8_t* Replay_Voxel(const OwnedVoxelProjection* voxel, VoxelPixels& pixels,
    const SpriteRasterCommand& cmd)
{
    if (!voxel) return nullptr;
    Replay_Voxel_Projection(voxel->projection, pixels);
    const int radius=cmd.mode==SceneRasterMode::ShadowSprite ? int((cmd.tint>>25)&3) : 0;
    if (radius) {
        // Mirror SunVoxel in the shader. Only the clipped destination is
        // requested, but the source taps can still read the rest of the pose.
        static thread_local VoxelPixels filtered;
        const int side=radius+1, divisor=side*side*side*side;
        for (int y=int(voxel->y);y<int(voxel->y)+cmd.height;++y)
            for (int x=int(voxel->x);x<int(voxel->x)+cmd.width;++x) {
                int sum=0;
                for (int j=-radius;j<=radius;++j) for (int i=-radius;i<=radius;++i)
                    if (unsigned(x+i)<256 && unsigned(y+j)<256)
                        sum+=pixels[(y+j)*256+x+i]*(side-std::abs(i))*(side-std::abs(j));
                filtered[y*256+x]=static_cast<unsigned char>((sum+divisor/2)/divisor);
            }
        return filtered.data()+voxel->y*256+voxel->x;
    }
    return pixels.data() + voxel->y * Dx11VoxelRaster::Width + voxel->x;
}

template<class Token, class Opaque>
void Decode_RLE(const SpriteRasterCommand& command, const SpriteRasterRow& row, Token token, Opaque opaque)
{
    unsigned cursor = 0;
    int remaining = row.leadSkip;
    while (remaining > 0) {
        if (cursor == row.rleSize) return;
        if (token(cursor++)) {
            --remaining;
        } else {
            if (cursor == row.rleSize) return;
            remaining -= token(cursor++);
        }
    }
    // A leading run can overshoot the clip. Only target planes advance
    // by the overshoot. A later pan must not restart the Z sequence.
    const int cut = row.depthOffset != SpriteRasterRow::FlatDepth && !Is_Warp(command.mode)
        ? int(row.firstColumn) : 0;
    const int firstX = -remaining - cut;
    for (int x = firstX; x < command.width && cursor < row.rleSize;) {
        const unsigned index = token(cursor++);
        if (!index) {
            if (cursor == row.rleSize) break;
            x += token(cursor++);
            continue;
        }
        if (x >= 0) opaque(x, index, x - firstX);
        ++x;
    }
}

template<class DrawPixel>
void Decode_Row(const SpriteRasterCommand& command, const SpriteRasterRow& row,
    const unsigned char* bytes, const std::uint8_t* voxelRow, DrawPixel drawPixel)
{
    if (command.mode == SceneRasterMode::Spark) {
        drawPixel(0, 0, command.baseZ);
        return;
    }
    if (Is_Terrain(command.mode)) {
        if (!row.pixelCount) return;
        const auto* depth = Has_Terrain_Depth(command.mode) ? bytes + row.depthOffset : nullptr;
        for (unsigned column = 0; column < row.pixelCount; ++column) {
            const unsigned index = bytes[row.rleOffset + column];
            if (Is_Terrain_Extra(command.mode) && !index) continue;
            const auto incoming = static_cast<unsigned short>(command.baseZ + (depth ? depth[column] : 0));
            drawPixel(row.firstColumn + column, index, incoming);
        }
        return;
    }

    if (command.mode == SceneRasterMode::IndexedSprite ||
        (!voxelRow && row.pixelCount && (command.mode == SceneRasterMode::ShadowSprite || Is_Blend(command.mode))))
        voxelRow = bytes + row.rleOffset;
    if (voxelRow) {
        const auto* lift = command.mode==SceneRasterMode::ShadowSprite && row.depthOffset!=SpriteRasterRow::FlatDepth
            ? bytes+row.depthOffset : nullptr;
        for (int x = 0; x < command.width; ++x) {
            if (const unsigned index = voxelRow[x]) drawPixel(x, index, row.baseZ-(lift ? lift[x] : 0));
        }
        return;
    }

    const auto* source = bytes + row.rleOffset;
    const auto* zShape = row.depthOffset == SpriteRasterRow::FlatDepth
        ? nullptr : reinterpret_cast<const signed char*>(bytes + row.depthOffset);
    Decode_RLE(command, row, [source](unsigned i) { return source[i]; }, [&](int x, unsigned index, int i) {
        drawPixel(x, index, zShape ? row.baseZ - zShape[i] : row.baseZ);
    });
}

template<class Pixel, class DrawPixel>
void Decode_Ordered_Row(const SpriteRasterCommand& command, const SpriteRasterRow& row,
    const unsigned char* bytes, int y, unsigned& cursor, Pixel pixel, DrawPixel drawPixel)
{
    // The published copy can have a different pitch and origin. Only
    // bytes inside the original write rectangle can depend on this draw.
    const auto sample = [&](unsigned origin, unsigned offset, unsigned i) {
        const unsigned relative = origin - SpriteRasterCommand::AliasOrigin + i;
        const unsigned line = relative / command.Ordered_Pitch();
        const unsigned column = relative % command.Ordered_Pitch();
        if (line < unsigned(command.height) && column < unsigned(command.width * 2))
            return pixel(column / 2, line) + (column & 1);
        return bytes + offset + i;
    };
    auto data = row;
    const bool stream = row.Header_Bytes(command.mode) != 0;
    if (stream) {
        if (!row.Header_Fits(command.mode, cursor)) return;
        data.rleOffset += cursor + 2;
        data.pixelCount += cursor + 2;
        data.firstColumn = 0;
    }
    Decode_RLE(command, data, [&](unsigned i) { return *sample(data.pixelCount, data.rleOffset, i); },
        [&](int x, unsigned index, int i) {
            const auto* z = row.depthOffset == SpriteRasterRow::FlatDepth ? nullptr :
                sample(command.Depth_Origin() + y * (command.Ordered_Pitch() / 2), row.depthOffset, i);
            drawPixel(x, index, z ? row.baseZ - static_cast<signed char>(*z) : row.baseZ, z);
        });
    if (stream && y + 1 < command.height) {
        // A row can overwrite its own length. Both bytes must be sampled
        // after its last store, including across unaligned word boundaries.
        const unsigned low = *sample(row.pixelCount, row.rleOffset, cursor);
        const unsigned high = *sample(row.pixelCount, row.rleOffset, cursor + 1);
        cursor += low | (high << 8);
    }
}

template<class DrawPixel>
void Decode_Scene_Row(const SpriteRasterCommand& command, const SpriteRasterRow& row,
    const unsigned char* bytes, const std::uint8_t* voxelRow, int y, unsigned short* dest, int pitch,
    unsigned& cursor, DrawPixel drawPixel)
{
    if (!command.Ordered_RLE()) {
        Decode_Row(command, row, bytes, voxelRow, drawPixel);
        return;
    }
    Decode_Ordered_Row(command, row, bytes, y, cursor,
        [&](int x, int line) { return reinterpret_cast<const unsigned char*>(dest + (line - y) * pitch + x); },
        drawPixel);
}

bool Is_Color_Mask(SceneRasterMode mode)
{
    return mode == SceneRasterMode::ExtensionArgb || mode == SceneRasterMode::Spotlight ||
        mode == SceneRasterMode::GlyphMask || mode == SceneRasterMode::GlyphAlpha ||
        mode == SceneRasterMode::Solid || mode == SceneRasterMode::HudImage || mode == SceneRasterMode::HudShade;
}

bool Is_Integer_Primitive(SceneRasterMode mode)
{
    return mode == SceneRasterMode::MaskedLine || mode == SceneRasterMode::ParametricLine ||
        mode == SceneRasterMode::MidpointEllipse || mode == SceneRasterMode::PingPongGradient;
}

unsigned Row_Index(const SpriteRasterCommand& command, unsigned y)
{
    return command.firstRow + (command.mode == SceneRasterMode::Solid || command.mode == SceneRasterMode::HudShade ? 0 : y);
}

void Replay_Mask_Row(unsigned short* dest, const unsigned char* bytes, const SpriteRasterRow& row,
    const SpriteRasterCommand& command)
{
    if (command.mode == SceneRasterMode::Solid) {
        if (!command.shadeOffset) {
            std::fill_n(dest, command.width, static_cast<unsigned short>(command.tint));
            return;
        }
        // Only a CPU access or recovery needs these pixels. Each depends
        // on its previous RGB565 value and the legacy divisor is 256.
        const unsigned weight = command.shadeOffset - 1;
        if (command.width >= 32 && YR::Simd::raster.blend)
            return YR::Simd::raster.blend(dest, command.width, static_cast<unsigned short>(command.tint), weight);
        const auto channel = [&](unsigned before, unsigned mask) {
            return (((command.tint & mask) * weight + (before & mask) * (255 - weight)) >> 8) & mask;
        };
        for (int x = 0; x < command.width; ++x) {
            const unsigned before = dest[x];
            dest[x] = static_cast<unsigned short>(channel(before, 0xf800) |
                channel(before, 0x07e0) | channel(before, 0x001f));
        }
        return;
    }
    if (command.mode == SceneRasterMode::HudShade) {
        if (command.width >= 32 && command.tint <= 255 && YR::Simd::raster.blend)
            return YR::Simd::raster.blend(dest, command.width, 0, 255 - command.tint);
        for (int x = 0; x < command.width; ++x) {
            const auto channel = [&](unsigned mask) { return (((dest[x] & mask) * command.tint) >> 8) & mask; };
            dest[x] = static_cast<unsigned short>(channel(0xf800) | channel(0x07e0) | channel(0x001f));
        }
        return;
    }
    auto* mask = bytes + row.rleOffset;
    if (command.mode == SceneRasterMode::HudImage) {
        if (command.paletteOffset) {
            // CPU read or submit failure. Match the shader's clipped phase.
            for (int x = 0; x < command.width; ++x) {
                const unsigned at = 2u * ((x * command.shadeOffset + unsigned(command.baseZ)) / command.paletteOffset);
                const unsigned short color = mask[at] | (mask[at + 1] << 8);
                if (!command.tint || color) dest[x] = color;
            }
        } else if (!command.tint) std::memcpy(dest, mask, row.rleSize);
        else if (!YR::Simd::TryKeyCopy<2>(dest, mask, command.width)) {
            for (int x = 0; x < command.width; ++x) {
                const unsigned short color = mask[2*x] | (mask[2*x+1] << 8);
                if (color) dest[x] = color;
            }
        }
        return;
    }
    if (command.mode == SceneRasterMode::ExtensionArgb) {
        Blend_Extension_Row(dest, reinterpret_cast<const std::uint32_t*>(mask), command.width);
        return;
    }
    if (command.mode == SceneRasterMode::GlyphAlpha) {
        YR::Text::BlendGlyphRow(dest, mask, command.width, command.tint);
        return;
    }
    if (command.mode == SceneRasterMode::Spotlight) {
        if (!command.tint) {
            Brighten_Color_565(const_cast<unsigned char*>(mask), dest, command.width,
                command.width * sizeof(*dest), command.width, 1);
        } else {
            for (int x = 0; x < command.width; ++x) dest[x] = Spotlight565(dest[x], mask[x], command.tint);
        }
        return;
    }
    for (int x = 0; x < command.width; ++x) {
        const int bit = row.leadSkip + x;
        if (mask[bit >> 3] & (0x80u >> (bit & 7))) dest[x] = static_cast<unsigned short>(command.tint);
    }
}

constexpr RleBlend565 Blend565(SceneRasterMode mode, unsigned tint)
{
    return RleBlend565(mode == SceneRasterMode::Blend50 ? 50u :
                       mode == SceneRasterMode::Blend25 ? 25u : 75u, tint);
}

unsigned short Resolve_Color(const SpriteRasterCommand& command, const std::vector<unsigned>& tables,
    unsigned index, unsigned alpha, unsigned short before);

void Replay_Mask(unsigned short* pixels, int pitch, const SpriteRasterCommand& command)
{
    auto* bytes = reinterpret_cast<unsigned char*>(batch.bytes.data());
    for (int y = 0; y < command.height; ++y) {
        auto* dest = pixels + y * pitch;
        const auto& row = batch.rows[Row_Index(command, y)];
        if (Is_Hud_Art(command)) {
            Decode_Row(command, row, bytes, nullptr, [&](int x, unsigned index, int) {
                dest[x] = Resolve_Color(command, batch.tables, index, 0, dest[x]);
            });
        } else Replay_Mask_Row(dest, bytes, row, command);
    }
}

// Only software access or presentation failure needs these samples. Walk the
// major steps in the affected block, never its entire bounding rectangle.
template<class ReadAlpha>
void Replay_Integer_Line(const SpriteRasterCommand& command, const SpriteRasterRow& slope,
    unsigned short* pixels, int pitch, ReadAlpha readAlpha, unsigned short* copy = nullptr, int copyPitch = 0)
{
    if (command.mode == SceneRasterMode::PingPongGradient) {
        Replay_Gradient_Line(command, slope, pixels, pitch, copy, copyPitch);
        return;
    }
    if (command.mode == SceneRasterMode::MidpointEllipse) {
        const int cx = command.baseZ, cy = int(command.shadeOffset);
        const int rx = slope.firstColumn, ry = slope.pixelCount;
        const bool steep = command.paletteOffset != 0;
        const MidpointArc arc = steep ? MidpointArc{ry, rx} : MidpointArc{rx, ry};
        // Recovery only. Each major step has at most one covered sample.
        for (int i = 0; i < (steep ? command.height : command.width); ++i) {
            const int j = arc.Across(std::abs(i - (steep ? cy : cx)));
            const int x = steep ? (cx > 0 ? cx - j : cx + j) : i;
            const int y = steep ? i : (cy > 0 ? cy - j : cy + j);
            if (x < 0 || x >= command.width || y < 0 || y >= command.height) continue;
            if (pixels) pixels[y * pitch + x] = static_cast<unsigned short>(command.tint);
            if (copy) copy[y * copyPitch + x] = static_cast<unsigned short>(command.tint);
        }
        return;
    }
    const bool steep = command.paletteOffset & MaskedLineFlags::Steep;
    const bool up = command.paletteOffset & MaskedLineFlags::Up;
    const bool onZero = command.paletteOffset & MaskedLineFlags::OnZero;
    const int steps = steep ? command.height : command.width;
    unsigned remainder = command.baseZ;
    int level = 0;
    for (int step = 0; step < steps; ++step) {
        if (command.shadeOffset & (1u << (step & 15))) {
            const int x = steep ? level : step;
            const int row = steep ? step : level;
            const int y = up ? command.height - 1 - row : row;
            if (command.mode == SceneRasterMode::ParametricLine || (readAlpha(x, y) == 0) == onZero) {
                if (pixels) pixels[y * pitch + x] = static_cast<unsigned short>(command.tint);
                if (copy) copy[y * copyPitch + x] = static_cast<unsigned short>(command.tint);
            }
        }
        remainder += slope.firstColumn;
        if (remainder >= slope.pixelCount) {
            remainder -= slope.pixelCount;
            ++level;
        }
    }
}

void Replay_Pending_Line(const SpriteRasterCommand& command, unsigned short* pixels, int pitch,
    unsigned short* copy, int copyPitch)
{
    const bool masked = command.mode == SceneRasterMode::MaskedLine;
    const auto first = !masked ? 0 : Shroud_Offset(*AlphaBuffer, {command.x, command.y - AlphaBuffer->Get_Bounds().Y},
        command.width, command.height, false);
    const auto stride = masked ? AlphaBuffer->Get_Buffer_Width() : 0;
    Replay_Integer_Line(command, batch.rows[command.firstRow], pixels, pitch, [&](int x, int y) {
        const auto address = AlphaBuffer->Wrap_Overflow(first + (y * stride + x) * sizeof(unsigned short));
        return *reinterpret_cast<const unsigned short*>(address);
    }, copy, copyPitch);
}

bool Passes_Depth(SceneRasterMode mode, int incoming, unsigned short previous)
{
    return Has_Terrain_Depth(mode) ? incoming <= previous : incoming < previous;
}

unsigned short Resolve_Color(const SpriteRasterCommand& command, const std::vector<unsigned>& tables,
    unsigned index, unsigned alpha, unsigned short before)
{
    if (command.mode == SceneRasterMode::ShadowSprite) {
        return Shadow565(before, command.tint, index);
    }
    if (command.mode == SceneRasterMode::Spark) {
        if (!alpha) return before;
        const auto channel = [&](unsigned shift) {
            const unsigned value = (command.tint >> shift) & 255u;
            return alpha < 127 ? (value * alpha) >> 7 : value;
        };
        return static_cast<unsigned short>(DSurface::Build_Hicolor_Pixel(channel(16), channel(8), channel(0)));
    }
    const unsigned shade = command.Unlit() || Is_Hud_Art(command) ? 0 : tables[command.shadeOffset + alpha];
    const unsigned color = tables[command.paletteOffset + (shade | index)];
    const auto mode = Is_Warp(command.mode)
        ? static_cast<SceneRasterMode>(static_cast<unsigned>(SceneRasterMode::Blend25)
            + (static_cast<unsigned>(command.mode) - static_cast<unsigned>(SceneRasterMode::Warp25)) % 3)
        : command.mode;
    if (Is_Blend(mode)) return Blend565(mode, command.tint)(color, before);
    return static_cast<unsigned short>(color | command.tint);
}

#include "game/gpu_chrono_replay.inc"

// Only CPU access or submission failure reaches this walk. Pending and
// published snapshots have separate storage. Borrow the unused alpha bits
// under their normal exclusive access, then restore the immutable prefix.
static void Replay_Cropped_RLE(const SpriteRasterCommand& cmd, unsigned short* pixels, int pitch,
    const ReplayTarget* pending, PublishedScene* scene, unsigned short* copy = nullptr, int copyPitch = 0)
{
    const auto& rows = pending ? batch.rows : scene->rows;
    auto& words = pending ? batch.bytes : scene->bytes;
    const auto& tables = pending ? batch.tables : scene->tables;
    OrderedRleCrop crop;
    std::memcpy(&crop, words.data() + cmd.Crop_Word(), sizeof(crop));
    auto* saved = words.data() + cmd.Crop_Word() + 4;
    auto walk = cmd;
    walk.width = crop.width;
    walk.height += crop.top;
    walk.Bind_Ordered_RLE(crop.pitch, cmd.Depth_Origin());
    const bool lit = cmd.mode != SceneRasterMode::ShadowSprite && !cmd.Unlit();
    const auto pixel = [&](unsigned x, unsigned y) {
        if (!crop.Visible(x, y, cmd.width)) {
            const auto* base = saved + 2 * crop.Slot(x, y, cmd.width);
            return reinterpret_cast<const unsigned char*>(base) + ((base[1] & 256u) ? 6 : 0);
        }
        return reinterpret_cast<const unsigned char*>(pixels + (y - crop.top) * pitch + (x - crop.left));
    };
    unsigned cursor = 0;
    for (int y = 0; y < walk.height; ++y) {
        const auto& row = rows[cmd.firstRow + y];
        Decode_Ordered_Row(walk, row, reinterpret_cast<const unsigned char*>(words.data()), y, cursor, pixel,
            [&](unsigned x, unsigned index, int incoming, const unsigned char* sample) {
                if (!crop.Visible(x, y, cmd.width)) {
                    // Each destination is visited once. Its initial color
                    // and depth remain in word zero, even for a black store.
                    auto* base = saved + 2 * crop.Slot(x, y, cmd.width);
                    if (incoming < int(base[0] >> 16)) {
                        const auto color = Resolve_Color(cmd, tables, index, base[1], static_cast<unsigned short>(base[0]));
                        base[1] |= 256u | (unsigned(color) << 16);
                    }
                    return;
                }
                const int dx = int(x - crop.left), dy = y - int(crop.top);
                auto& color = pixels[dy * pitch + dx];
                const auto at = scene ? (cmd.y + dy) * scene->width + cmd.x + dx : 0u;
                auto& z = pending ? *Blit_Wrap_Z_Buffer(Depth_Row(pending->depth, pending->depthStride, dy) + dx)
                                  : scene->depth[at];
                if (incoming >= z) return;
                const auto alpha = !lit ? 0 : scene ? scene->alpha[at]
                    : *Blit_Wrap_A_Buffer(Alpha_Row(pending->alpha, pending->alphaStride, dy) + dx);
                color = Resolve_Color(cmd, tables, index, alpha, color);
                if (copy) copy[dy * copyPitch + dx] = color;
                if (cmd.depthWrite) z = static_cast<unsigned short>(
                    sample ? row.baseZ - static_cast<signed char>(*sample) : incoming);
            });
    }
    // Exactly the discarded slots, once per software replay. No allocation
    // or second RLE decode, and the next pan can copy these words verbatim.
    for (unsigned i = 0; i < crop.Hidden(cmd); ++i) saved[2 * i + 1] &= 255u;
}

// Caller proves the active slices are contiguous. Retain strict Z and
// quantize each RGB565 layer before it becomes the next layer's background.
void Replay_Blend_Row(const SpriteRasterCommand& c, const SpriteRasterRow& row,
    const unsigned char* bytes, const std::uint8_t* voxel, const std::vector<unsigned>& tables,
    unsigned short* dest, unsigned short* depth, const unsigned short* alpha, unsigned short* mirror)
{
    const auto mix = Blend565(c.mode, c.tint);
    const auto* palette = tables.data() + c.paletteOffset;
    const auto* shades = c.Unlit() ? nullptr : tables.data() + c.shadeOffset;
    Decode_Row(c, row, bytes, voxel, [&](int x, unsigned index, int z) {
        if (z >= depth[x]) return;
        const unsigned shade = shades ? shades[alpha[x]] : 0;
        dest[x] = mix(palette[shade | index], dest[x]);
        if (mirror) mirror[x] = dest[x];
        if (c.depthWrite) depth[x] = static_cast<unsigned short>(z);
    });
}

// A CPU access (e.g. a selection overlay) can resolve a whole ship before
// publication. Keep the already projected, clipped indices for the water
// pass. The sprite shader checks the final colour and Z before tagging, so a
// later HUD edit cannot become the ship's reflection. No second VXL render.
static unsigned Keep_Reflected_Rows(const SpriteRasterCommand& cmd, const unsigned char* pixels)
{
    const auto words = batch.bytes.size();
    const auto rows = batch.rows.size();
    const auto size = unsigned(cmd.width) * unsigned(cmd.height); // Clipped to the 256x256 atlas.
    if (words > (UINT_MAX - size) / 4 || rows > UINT_MAX - unsigned(cmd.height)) return UINT_MAX;
    try {
        batch.bytes.resize(words + (size + 3) / 4);
        batch.rows.resize(rows + cmd.height);
    } catch (const std::bad_alloc&) {
        batch.bytes.resize(words);
        return UINT_MAX; // The completed CPU draw remains valid without a reflection.
    }
    auto* indices = reinterpret_cast<unsigned char*>(batch.bytes.data() + words);
    for (int y = 0; y < cmd.height; ++y) {
        const unsigned dest = unsigned(y * cmd.width);
        std::memcpy(indices + dest, pixels + y * Dx11VoxelRaster::Width, cmd.width);
        batch.rows[rows + y] = {unsigned(words * 4) + dest, unsigned(cmd.width), SpriteRasterRow::FlatDepth,
            batch.rows[cmd.firstRow + y].baseZ};
    }
    return unsigned(rows);
}

static void Replay_Locked(const SpriteRasterCommand& command, const OwnedVoxelProjection* projection,
    const ReplayTarget& target, const unsigned short* snapshot, unsigned short* pixels, int pitch,
    unsigned short* copyPixels, int stride, unsigned* reflectedRow)
{
    if (Is_Depth_Line(command.mode)) {
        if (command.mode == SceneRasterMode::RgbMultiplyingLine) {
            const int back = Line_Alpha_Back(command, batch.rows[command.firstRow]);
            Shroud_Read(Rect(command.x - back, command.y, 1, command.height));
        } else if (target.alpha) {
            auto alphaArea = Bounds(command);
            alphaArea.X -= int(Line_Alpha_Back(command, batch.rows[command.firstRow]));
            Shroud_Read(alphaArea);
        }
        Replay_Depth_Line(command, batch.rows[command.firstRow], pixels, pitch,
            [&](int x, int y) -> unsigned short& {
                return *Blit_Wrap_Z_Buffer(Depth_Row(target.depth, target.depthStride, y) + x);
            }, [&](int x, int y) {
                return *Blit_Wrap_A_Buffer(Alpha_Row(target.alpha, target.alphaStride, y) + x);
            }, copyPixels, stride);
        return;
    }
    if (target.alpha && command.mode != SceneRasterMode::ShadowSprite && !command.Unlit()) {
        Shroud_Read(Bounds(command));
    }
    if (Is_Transition(command.mode)) {
        Replay_Transition(command, snapshot, pixels, pitch);
        if (copyPixels) Replay_Transition(command, snapshot, copyPixels, stride);
        return;
    }
    if (Is_Scene_Effect(command.mode)) {
        Replay_Scene_Effect(command, batch.rows, batch.bytes, pixels, pitch,
            [&](int x, int y) { return *Blit_Wrap_Z_Buffer(Depth_Row(target.depth, target.depthStride, y) + x); },
            copyPixels, stride);
        return;
    }
    if (Is_Integer_Primitive(command.mode)) {
        Replay_Pending_Line(command, pixels, pitch, copyPixels, stride);
        return;
    }
    if (command.mode == SceneRasterMode::Spark) {
        if (command.baseZ < *target.depth && *target.alpha) {
            *pixels = Resolve_Color(command, batch.tables, 0, *target.alpha, 0);
            if (copyPixels) *copyPixels = *pixels;
        }
        return;
    }
    // An unlit RLE blend with base Z -1 still has a live depth plane.
    if (Is_Color_Mask(command.mode) || (!target.depth && Is_Hud_Art(command))) {
        Replay_Mask(pixels, pitch, command);
        if (copyPixels) Replay_Mask(copyPixels, stride, command);
        return;
    }
    if (command.Cropped_RLE()) {
        Replay_Cropped_RLE(command, pixels, pitch, &target, nullptr, copyPixels, stride);
        return;
    }
    const auto* bytes = reinterpret_cast<const unsigned char*>(batch.bytes.data());
    const bool warp = Is_Warp(command.mode);
    const unsigned lampDaylight=command.Has_Emission_RGB() ? sunLight.Tint() : 0;
    const bool readsAlpha = command.mode != SceneRasterMode::ShadowSprite && !command.Unlit();
    VoxelPixels voxelPixels;
    const auto* voxel = Replay_Voxel(projection, voxelPixels, command);
    // Ordinary opaque writes do not read the destination or sample it as
    // live RLE input. Hoist mode, table and ring checks out of their pixels.
    const bool writeDepth = command.depthWrite != 0;
    const bool direct = target.depth && !command.Ordered_RLE();
    const bool shadow = direct && command.mode == SceneRasterMode::ShadowSprite;
    const bool blend = direct && !command.lightStride && Is_Blend(command.mode) && (target.alpha || !readsAlpha);
    const bool flat = !target.depth && !writeDepth &&
        (command.mode == SceneRasterMode::Terrain || command.mode == SceneRasterMode::TerrainExtra);
    const bool opaque = (direct || flat) && !command.lightStride && target.alpha && !Is_Hud_Art(command) &&
        (command.mode == SceneRasterMode::LitSprite || command.mode == SceneRasterMode::IndexedSprite ||
         command.mode == SceneRasterMode::Voxel || Is_Terrain(command.mode));
    const auto* palette = opaque ? batch.tables.data() + command.paletteOffset : nullptr;
    const auto* shades = opaque ? batch.tables.data() + command.shadeOffset : nullptr;
    const bool equal = Has_Terrain_Depth(command.mode);
    const auto rowBytes = static_cast<RasterBufferAddress>(command.width) * sizeof(unsigned short);
    unsigned cursor = 0;
    for (int y = 0; y < command.height; ++y) {
        auto* dest = pixels + pitch * y;
        auto* depth = target.depth ? Depth_Row(target.depth, target.depthStride, y) : nullptr;
        auto* alpha = Alpha_Row(target.alpha, target.alphaStride, y);
        const auto* voxelRow = voxel ? voxel + Dx11VoxelRaster::Width * y : nullptr;
        const auto& row = batch.rows[command.firstRow + y];
        auto* sun=pendingSun.Receiver(target.surface,command,y);
        if ((opaque || shadow || blend) &&
            (flat || reinterpret_cast<RasterBufferAddress>(depth) + rowBytes <= DepthBuffer->Get_Buffer_End()) &&
            (!readsAlpha || reinterpret_cast<RasterBufferAddress>(alpha) + rowBytes <= AlphaBuffer->Get_Buffer_End())) {
            auto* mirror = copyPixels ? copyPixels + stride * y : nullptr;
            if (blend) {
                Replay_Blend_Row(command, row, bytes, voxelRow, batch.tables, dest, depth, alpha, mirror);
            } else if (flat) {
                // Flat TMP spans have no Z plane. Zero is transparent only
                // for extra art, which Decode_Row handles before this store.
                Decode_Row(command, row, bytes, voxelRow, [&](int x, unsigned index, int) {
                    dest[x] = static_cast<unsigned short>(palette[shades[alpha[x]] | index] | command.tint);
                    if (mirror) mirror[x] = dest[x];
                });
            } else if (shadow) {
                Decode_Row(command, row, bytes, voxelRow, [&](int x, unsigned index, int incoming) {
                    if (incoming >= depth[x]) return;
                    dest[x] = MergeSun565(dest[x],command.tint,index,sun ? sun+x : nullptr);
                    if (mirror) mirror[x] = dest[x];
                    if (writeDepth) depth[x] = static_cast<unsigned short>(incoming);
                });
            } else if (writeDepth) {
                Decode_Row(command, row, bytes, voxelRow, [&](int x, unsigned index, int incoming) {
                    if (equal ? incoming > depth[x] : incoming >= depth[x]) return;
                    dest[x] = static_cast<unsigned short>(palette[shades[alpha[x]] | index] | command.tint);
                    if (mirror) mirror[x] = dest[x];
                    depth[x] = static_cast<unsigned short>(incoming);
                });
            } else {
                // Only sprites test Z without writing it. Keep their strict
                // comparison outside the depth-writing TMP/SHP pixel path.
                Decode_Row(command, row, bytes, voxelRow, [&](int x, unsigned index, int incoming) {
                    if (incoming >= depth[x]) return;
                    dest[x] = static_cast<unsigned short>(palette[shades[alpha[x]] | index] | command.tint);
                    if (mirror) mirror[x] = dest[x];
                });
            }
            continue;
        }
        const unsigned distance = warp ? row.firstColumn : 0;
        Decode_Scene_Row(command, row, bytes, voxelRow, y, dest, pitch, cursor,
            [&](int x, unsigned index, int incoming, const unsigned char* sample = nullptr) {
            auto* z = depth ? Blit_Wrap_Z_Buffer(depth + x) : nullptr;
            if (z && !Passes_Depth(command.mode, incoming, *z)) return;
            const unsigned a = readsAlpha ? *Blit_Wrap_A_Buffer(alpha + x) : 0;
            if (warp && a >= 256) return;
            if (command.lightStride) {
                const auto source=batch.tables[command.paletteOffset+(batch.tables[command.shadeOffset+a]|command.Light_Index(index))];
                dest[x]=command.Apply_Light(static_cast<unsigned short>(source),
                    &bytes[command.Light_Byte(x,y)],index,a!=0,lampDaylight) | static_cast<unsigned short>(command.tint);
            } else if (sun) dest[x]=MergeSun565(dest[x],command.tint,index,sun+x);
            else dest[x] = Resolve_Color(command, batch.tables, index, a, dest[x + distance]);
            if (copyPixels) copyPixels[stride * y + x] = dest[x];
            // The blitter reads the signed sample again AFTER the color store.
            if (command.depthWrite) *z = static_cast<unsigned short>(
                sample ? row.baseZ - static_cast<signed char>(*sample) : incoming);
        });
    }
    if (reflectedRow && voxel) *reflectedRow = Keep_Reflected_Rows(command, voxel);
}

// Acquire both surfaces before writing either color or the shared Z plane.
// Borrowed spans already have an owner and must not be unlocked here.
class ReplayLock {
    Surface* locked;
public:
    unsigned short* const pixels;

    ReplayLock(Surface* surface, int x, int y, unsigned short* borrowed = nullptr)
        : locked(borrowed ? nullptr : surface),
          pixels(locked ? static_cast<unsigned short*>(locked->Lock({x, y})) : borrowed) {}
    ReplayLock(const ReplayLock&) = delete;
    ReplayLock& operator=(const ReplayLock&) = delete;
    ~ReplayLock() { if (locked && pixels) locked->Unlock(); }
};

static bool Replay_Draw(const PendingDraw& pending, unsigned* reflectedRow)
{
    const auto& command = pending.command;
    if (command.No_Software_Pixels()) return true;
    const unsigned short* snapshot = nullptr;
    if (command.mode == SceneRasterMode::Chrono) {
        if (!batch.chrono || !(snapshot = batch.chrono->Software())) return false;
    }
    const auto& target = pending.target;
    const auto& mirror = batch.Mirror(pending);
    const SpriteLockScope suppress(target.surface, mirror.surface);
    const ReplayLock primary(target.surface, command.x, command.y, target.pixels);
    if (!primary.pixels) return false;
    const ReplayLock copy(mirror.surface, mirror.x, mirror.y);
    if (mirror.surface && !copy.pixels) return false;

    // A warp can sample from the next scanline beyond its write bounds.
    if (batch.base.deferred && Is_Warp(command.mode) && batch.base.Tracks(target.surface))
        batch.base.deferred.Restore();
    Damage_Terrain_Base(target.surface, Bounds(command));
    if (mirror.surface) Damage_Terrain_Base(mirror.surface, mirror.Bounds(command));
    Replay_Locked(command, pending.voxel.get(), target, snapshot, primary.pixels,
        (target.pixels ? target.pitch : target.surface->Stride()) / 2,
        copy.pixels, copy.pixels ? mirror.surface->Stride() / 2 : 0, reflectedRow);
    return true;
}

bool Replay(const PendingDraw& pending)
{
    return Replay_Draw(pending, nullptr);
}

// Conservative bounds, local to one access. No persistent spatial index
// to maintain across scrolls, aliases or ordered queue compaction.
struct ReplayBox {
    int left = INT_MAX, top = INT_MAX, right = INT_MIN, bottom = INT_MIN;

    void Include(TerrainRect r)
    {
        left = (std::min)(left, r.x);
        top = (std::min)(top, r.y);
        right = (std::max)(right, r.x + r.width);
        bottom = (std::max)(bottom, r.y + r.height);
    }

    bool Hits(int x, int y, int width, int height) const
    {
        return y < bottom && top < y + height && x < right && left < x + width;
    }
};

// Two projections of 32-pixel cells. Bits identify later draws, not surfaces.
// Folding a coordinate or reusing a bit can only add candidates: the exact
// depth, destination, copy and opaque row tests below remain authoritative.
struct ReplayPage {
    using Mask = std::uint64_t;
    Mask columns[64], rows[64];
    unsigned head[64];

    static Mask Axis(const Mask* bins, int at, int length)
    {
        if (length <= 0) return 0;
        const unsigned first = unsigned(at) >> 5;
        const unsigned span = ((unsigned(at) & 31) + unsigned(length) - 1) >> 5;
        Mask bits = bins[first & 63];
        for (unsigned i = 1; i <= (std::min)(span, 63u); ++i) bits |= bins[(first + i) & 63];
        return bits;
    }

    static void Mark(Mask* bins, int at, int length, Mask bit)
    {
        if (length <= 0) return;
        const unsigned first = unsigned(at) >> 5;
        const unsigned span = ((unsigned(at) & 31) + unsigned(length) - 1) >> 5;
        for (unsigned i = 0; i <= (std::min)(span, 63u); ++i) bins[(first + i) & 63] |= bit;
    }

    // A 32-pixel bin can contain thousands of disjoint narrow draws.
    // Fold exact columns into one word. Collisions only admit extra candidates.
    static Mask Columns(TerrainRect r)
    {
        if (r.width <= 0) return 0;
        if (r.width >= 64) return UINT64_MAX;
        return std::rotl((Mask{1} << r.width) - 1, r.x);
    }

    Mask Add(unsigned index, PendingDraw& draw, unsigned bucket, ReplayBox& box)
    {
        draw.selection.next = head[bucket];
        head[bucket] = index;
        const Mask bit = Mask{1} << bucket;
        const auto insert = [&](TerrainRect r) {
            box.Include(r);
            Mark(columns, r.x, r.width, bit);
            Mark(rows, r.y, r.height, bit);
            return Columns(r);
        };
        auto covered = insert(Coverage_On(draw, draw.target.surface).bounds);
        if (auto* mirror = batch.Mirror(draw).surface) covered |= insert(Coverage_On(draw, mirror).bounds);
        return covered;
    }

    Mask Candidates(TerrainRect r) const
    {
        const Mask y = Axis(rows, r.y, r.height);
        return y ? y & Axis(columns, r.x, r.width) : 0;
    }
};

// A single 64-bit projection saturates on a full terrain redraw. Give the
// first 1024 dependencies distinct bits, then chain collisions as before.
// Only initialize pages actually reached; no allocation or cross-frame state.
struct ReplayIndex {
    static constexpr unsigned Pages = 16;
    ReplayPage pages[Pages];
    unsigned slot = 0, used = 0;
    Batch::Targets targets;
    bool depth = false;
    std::uint64_t columns = 0;
    ReplayBox box;

    bool MayTouch(const PendingDraw& draw, TerrainRect dest, TerrainRect copy) const
    {
        const auto* mirror = batch.Mirror(draw).surface;
        if (!(depth && draw.target.depth) && !targets.Contains(draw.target.surface) &&
            !(mirror && targets.Contains(mirror))) return false;
        return (columns & (ReplayPage::Columns(dest) | ReplayPage::Columns(copy))) != 0;
    }

    void Add(unsigned index, PendingDraw& draw)
    {
        const unsigned page = (slot / 64) % Pages;
        if (page == used) pages[used++] = {};
        targets.Add(draw.target.surface);
        if (auto* mirror = batch.Mirror(draw).surface) targets.Add(mirror);
        depth |= draw.target.depth != nullptr;
        columns |= pages[page].Add(index, draw, slot++ & 63, box);
    }
};

bool Needs_Earlier_Draw(const PendingDraw& later, const Coverage<SpriteRasterRow>& area, const PendingDraw& earlier)
{
    if (earlier.command.No_Software_Pixels() || later.command.No_Software_Pixels()) return false;
    if ((later.target.surface == earlier.target.surface || (later.target.depth && earlier.target.depth)) &&
        Overlaps(area, Coverage_On(earlier, earlier.target.surface))) return true;
    const auto* previous = batch.Mirror(earlier).surface;
    if (later.target.surface != earlier.target.surface && later.target.surface == previous &&
        Overlaps(area, Coverage_On(earlier, later.target.surface))) return true;
    const auto* mirror = batch.Mirror(later).surface;
    return mirror && (mirror == earlier.target.surface || mirror == previous) &&
        Overlaps(Coverage_On(later, mirror), Coverage_On(earlier, mirror));
}

// Only a partial CPU read needs the transitive closure. Visit each earlier
// draw once, newest first. A newly selected predecessor immediately becomes
// a possible dependency for the rest of the prefix. Index zero is never
// inserted (there is nothing before it), so zero terminates each chain.
std::size_t Select_Predecessors(std::size_t selected, std::size_t& first, std::size_t last)
{
    const auto count = batch.pending.size();
    if (!selected || selected == count) return selected;
    std::size_t remaining = last + 1 - selected;
    if (!remaining) return selected; // A selected prefix already includes all dependencies.

    auto i = last;
    auto& tail = batch.pending[last];
    if (selected == 1 && !batch.Mirror(tail).surface) {
        // A single isolated read needs no index. Test its bounds directly
        // until a second draw is needed, then continue from there.
        const auto area = Coverage_On(tail, tail.target.surface);
        while (i) {
            const auto& earlier = batch.pending[i - 1];
            const auto& c = earlier.command;
            if (batch.Mirror(earlier).surface || Is_Warp(c.mode) ||
                (c.y < area.bounds.y + area.bounds.height && area.bounds.y < c.y + c.height &&
                 c.x < area.bounds.x + area.bounds.width && area.bounds.x < c.x + c.width)) {
                if (Needs_Earlier_Draw(tail, area, earlier)) break;
            }
            --i;
        }
        if (!i) return selected;
        first = i - 1;
        batch.pending[first].selection.selected = true;
        ++selected;
        remaining = i - 1;
        if (!remaining) return selected;
    }

    ReplayIndex index;
    index.Add(static_cast<unsigned>(last), tail);
    for (; i-- > 0;) {
        auto& draw = batch.pending[i];
        if (!draw.selection.selected) {
            --remaining;
            // Only selected predecessors expand this envelope. Distant
            // commands need no page probes, even when folded bins collide.
            const auto& mirror = batch.Mirror(draw);
            const auto& c = draw.command;
            if (!Is_Warp(c.mode) && !index.box.Hits(c.x, c.y, c.width, c.height) &&
                (!mirror.surface || !index.box.Hits(mirror.x, mirror.y, c.width, c.height))) continue;
            const auto dest = Coverage_On(draw, draw.target.surface).bounds;
            const auto copy = mirror.surface ? Coverage_On(draw, mirror.surface).bounds : TerrainRect{};
            if (!index.MayTouch(draw, dest, copy)) continue;
            // Adjacent overlapping commands form long chains. Try the newest
            // occupied bucket first, including after the page ring wraps.
            const auto newest = index.slot - 1;
            for (unsigned p = 0; p < index.used && !draw.selection.selected; ++p) {
                const auto& bins = index.pages[(newest / 64 - p) % ReplayIndex::Pages];
                auto bits = bins.Candidates(dest);
                if (mirror.surface) bits |= bins.Candidates(copy);
                while (bits && !draw.selection.selected) {
                    const auto recent = newest & 63;
                    const auto bit = !p && (bits & (ReplayPage::Mask{1} << recent))
                        ? recent : std::countr_zero(bits);
                    auto next = bins.head[bit];
                    do {
                        const auto& later = batch.pending[next];
                        if (Needs_Earlier_Draw(later, Coverage_On(later, later.target.surface), draw)) {
                            draw.selection.selected = true;
                            first = (std::min)(first, i);
                            ++selected;
                            break;
                        }
                        next = later.selection.next;
                    } while (next);
                    bits &= ~(ReplayPage::Mask{1} << bit);
                }
            }
            if (!draw.selection.selected) continue;
        }
        if (!remaining) break;
        if (draw.selection.selected) index.Add(static_cast<unsigned>(i), draw);
    }
    return selected;
}

bool Replay_Selected(ReplayRange range, const char* reason, const GpuReplayAccess* access = nullptr)
{
    auto selected = range.count;
    FrameCost::Timer cost(FrameCost::ReplaySelected);
    FrameCost::Add(FrameCost::SelectedReplays);
    const auto count = batch.pending.size();
    if (selected != count) {
        FrameCost::Timer dependencies(FrameCost::ReplayDependencies);
        selected = Select_Predecessors(selected, range.first, range.last);
    }
    // Include transitive predecessors. Compaction preserves every earlier slot.
    batch.terrain.Changed_From(selected == count ? 0 : range.first);
    FrameCost::Timer paint(FrameCost::ReplayPaint);
    const bool all = selected == count;
    auto kept = all ? std::size_t{} : range.first;
    // This is the only compaction that can consume a retained primary
    // without invalidating the saved surface pair. Record the cut once
    // as it passes; no scan, including on a failed lock and retry.
    const auto retained = batch.terrain.tile ? batch.terrain.retainedCommands : 0;
    for (auto i = kept; i < count; ++i) {
        auto& pending = batch.pending[i];
        auto& command = pending.command;
        const bool mirror = (command.tint & 0x80000000u) && pending.target.surface == CompositeSurface &&
            pending.target.depth && pending.target.alpha && !batch.Mirror(pending).surface && !command.Ordered_RLE() &&
            (command.mode == SceneRasterMode::Voxel || command.mode == SceneRasterMode::IndexedSprite ||
                command.mode == SceneRasterMode::LitSprite);
        unsigned reflectedRow = UINT_MAX;
        if ((!all && !pending.selection.selected) || command.No_Software_Pixels()) {
            pending.selection.selected = false;
            if (kept != i) batch.pending[kept] = std::move(pending);
            ++kept;
        } else if (!Replay_Draw(pending, mirror && pending.voxel ? &reflectedRow : nullptr)) {
            // Drop only completed draws. Keep the failed draw and the suffix
            // in submission order, unmarked for the next independent access.
            for (auto rest = i; rest < count; ++rest) batch.pending[rest].selection.selected = false;
            if (i < retained) batch.terrain.retainedCommands -= i - kept;
            batch.pending.erase(batch.pending.begin() + kept, batch.pending.begin() + i);
            return false;
        } else if ((mirror && (!pending.voxel || reflectedRow != UINT_MAX)) ||
                   (prepareWorldPasses && !pending.afterWorld && pending.target.depth && pending.target.alpha &&
                    (pending.target.surface == CompositeSurface || pending.target.surface == TileSurface) &&
                    (command.mode == SceneRasterMode::LitSprite || command.mode == SceneRasterMode::IndexedSprite) &&
                    command.shadeOffset != SpriteRasterCommand::NoShade &&
                    command.voxelSlot == SpriteRasterCommand::NoVoxel && !command.Ordered_RLE())) {
            // Keep only the existing draw metadata in this compaction pass.
            // A CPU lock may resolve opaque ore or a facade before the world
            // pass runs. The shader rechecks the winning color and depth.
            if (pending.voxel) {
                command.firstRow = reflectedRow;
                command.mode = SceneRasterMode::IndexedSprite;
                pending.voxel.reset();
            }
            command.voxelX = SpriteRasterCommand::MaterializedLight;
            pending.selection.selected = false;
            if (kept != i) batch.pending[kept] = std::move(pending);
            ++kept;
        } else if (Is_Terrain(command.mode) && ((pending.target.surface == TileSurface && TileSurface &&
                   (surfaceSettings.Ground() || pending.retainTerrainMaterial)) ||
                   ((prepareWorldPasses || (waterCamera.enabled && command.Water_Material())) &&
                    (pending.target.surface==TileSurface || pending.target.surface==CompositeSurface)))) {
            // Wipe_Depth resolves whole intersecting diamonds before it
            // redraws only a subrectangle. Keep the original TMP samples
            // for the untouched fringe, with the normal history budget.
            pending.command.voxelY=SpriteRasterCommand::MaterializedLight;
            pending.selection.selected=false;
            if (kept!=i) batch.pending[kept]=std::move(pending);
            ++kept;
        } else if (pending.command.emission > 0 && bloomSettings.enabled.load(std::memory_order_relaxed)) {
            const bool background = TileSurface && (pending.target.surface == TileSurface || batch.Mirror(pending).surface == TileSurface);
            auto& cmd = pending.command;
            const bool recover = (background || pending.target.surface == CompositeSurface) && pending.target.depth && pending.target.alpha &&
                (cmd.mode == SceneRasterMode::LitSprite || cmd.mode == SceneRasterMode::IndexedSprite) &&
                !cmd.Ordered_RLE() && cmd.voxelSlot == SpriteRasterCommand::NoVoxel &&
                cmd.emissionPaletteOffset != SpriteRasterCommand::NoShade &&
                (cmd.emissionPaletteOffset & SpriteRasterCommand::BuildingEmission);
            // A surviving tile command stays in the retained prefix. Save
            // and Matches already reject invalid mappings and budget loss.
            if (background && (!recover || pending.target.surface != TileSurface)) {
                const bool firstLoss = !batch.bloomBackgroundLost;
                batch.bloomBackgroundLost = true;
                if (!batch.frameActive && firstLoss) {
                    Map.IsForceCompleteRedraw = true;
                    Map.Flag_To_Redraw(GS_REDRAW_ALL);
                }
            }
            if (recover) {
                cmd.voxelX = SpriteRasterCommand::MaterializedLight;
                pending.selection.selected = false;
                if (kept != i) batch.pending[kept] = std::move(pending);
                ++kept;
            }
        }
        if (i + 1 == retained) batch.terrain.retainedCommands = kept;
    }
    batch.pending.resize(kept);
    paint.Stop();
    FrameCost::Add(FrameCost::ReplayCommands, static_cast<unsigned>(selected));
    Trace_Gpu_Path("replay_selected", reason, selected, 0, 0, access);
    return true;
}

bool Replay_Published(unsigned short* pixels, int pitch, const char* reason, PublishedScene& published,
    const GpuReplayAccess* access)
{
    FrameCost::Timer cost(FrameCost::ReplayPublished);
    // Allocate before changing any pixel, including a possible frozen cut.
    // Freeze_Chrono prevents nesting, so at most two scenes need storage.
    const auto prepare = [](PublishedScene& scene) {
        if (scene.depth.empty()) {
#if defined(YR_DX11_REPLAY_CHECK)
            if (failReplayAllocation) throw std::bad_alloc{};
#endif
            scene.depth.assign(std::size_t(scene.width) * scene.height, 0xffffu);
        }
        if (scene.alpha.empty()) scene.alpha.assign(std::size_t(scene.width) * scene.height, 127);
    };
    const unsigned short* snapshot = nullptr;
    try {
        published.Attach_Bar();
        prepare(published);
        if (published.chrono && !(snapshot = published.chrono->Software())) return false;
    } catch (const std::bad_alloc&) {
        return false;
    }
    if (&published == &YR::Display::published) pauseBase.Resolve();
    publishedSun.Reset();
    published.window.Restore({pixels, pitch});
    FrameCost::Add(FrameCost::PublishedReplays);
    FrameCost::Add(FrameCost::ReplayCommands, static_cast<unsigned>(published.commands.size()));
    Trace_Gpu_Path("replay_published", reason, published.commands.size(), 0, 0, access);
    published.alphaBands = 0; // Software shroud replay can write outside the last sparse bands.
    published.shroud.Replay(published.alpha, published.width);
    auto* bytes = reinterpret_cast<unsigned char*>(published.bytes.data());
    for (const auto& command : published.commands) {
        if (command.mode == SceneRasterMode::WaterWake || command.mode == SceneRasterMode::LocalLight || command.No_Software_Pixels()) continue;
        if (command.Cropped_RLE()) {
            Replay_Cropped_RLE(command, pixels + command.y * pitch + command.x, pitch, nullptr, &published);
            continue;
        }
        if (Is_Transition(command.mode)) {
            Replay_Transition(command, snapshot, pixels + command.y * pitch + command.x, pitch);
            continue;
        }
        if (Is_Scene_Effect(command.mode)) {
            Replay_Scene_Effect(command, published.rows, published.bytes, pixels + command.y * pitch + command.x,
                pitch, [&](int x, int y) { return published.depth[(command.y + y) * published.width + command.x + x]; });
            continue;
        }
        if (command.mode == SceneRasterMode::Radar) {
            // The mutable sidebar may already contain the next map.
            const auto* radar = published.Sidebar_Radar();
            assert(radar);
            if (radar) radar->Replay(pixels + command.y * pitch + command.x, pitch);
            continue;
        }
        if (command.mode == SceneRasterMode::RadarAlarm) {
            const auto first = published.rows[command.firstRow].rleOffset / 4;
            RadarOverlays::Replay_Line(command, published.bytes.data() + first,
                pixels + command.y * pitch + command.x, pitch);
            continue;
        }
        if (Is_Depth_Line(command.mode)) {
            const auto offset = command.y * published.width + command.x;
            const auto alphaOrigin = offset - Line_Alpha_Back(command, published.rows[command.firstRow]);
            Replay_Depth_Line(command, published.rows[command.firstRow], pixels + command.y * pitch + command.x, pitch,
                [&](int x, int y) -> unsigned short& { return published.depth[offset + y * published.width + x]; },
                [&](int x, int y) { return published.alpha[alphaOrigin + y * published.width + x]; });
            continue;
        }
        if (Is_Integer_Primitive(command.mode)) {
            const auto* alpha = published.alpha.data() + command.y * published.width + command.x;
            Replay_Integer_Line(command, published.rows[command.firstRow], pixels + command.y * pitch + command.x,
                pitch, [&](int x, int y) { return alpha[y * published.width + x]; });
            continue;
        }
        const bool warp = Is_Warp(command.mode);
        const bool blend = !command.Ordered_RLE() && !command.lightStride && Is_Blend(command.mode);
        const bool checkAlpha = warp && !Is_Unlit_Warp(command.mode);
        // Like Replay_Locked, specialize opaque rows once per command. The
        // published planes are contiguous, so no ring-wrap check is needed.
        const bool terrain = Is_Terrain(command.mode);
        const bool equal = Has_Terrain_Depth(command.mode);
        const bool flat = terrain && !equal;
        const bool opaque = !command.Ordered_RLE() && !command.Unlit() && !Is_Hud_Art(command) &&
            (terrain || command.mode == SceneRasterMode::LitSprite ||
             command.mode == SceneRasterMode::IndexedSprite || command.mode == SceneRasterMode::Voxel);
        const auto* palette = opaque ? published.tables.data() + command.paletteOffset : nullptr;
        const auto* shades = opaque ? published.tables.data() + command.shadeOffset : nullptr;
        VoxelPixels voxelPixels;
        const auto* voxel = command.voxelSlot == SpriteRasterCommand::NoVoxel ? nullptr
            : Replay_Voxel(published.voxels[command.voxelSlot].get(), voxelPixels, command);
        unsigned cursor = 0;
        for (int y = 0; y < command.height; ++y) {
            const auto row = static_cast<std::size_t>(command.y + y);
            const auto offset = row * published.width + command.x;
            auto* dest = pixels + row * pitch + command.x;
            const auto& data = published.rows[Row_Index(command, y)];
            if (Is_Color_Mask(command.mode)) {
                Replay_Mask_Row(dest, bytes, data, command);
                continue;
            }
            const auto* voxelRow = voxel ? voxel + Dx11VoxelRaster::Width * y : nullptr;
            if (blend) {
                Replay_Blend_Row(command, data, bytes, voxelRow, published.tables, dest,
                    published.depth.data() + offset, command.Unlit() ? nullptr : published.alpha.data() + offset, nullptr);
                continue;
            }
            if (opaque) {
                const auto* alpha = published.alpha.data() + offset;
                auto* depth = published.depth.data() + offset;
                if (flat && !command.depthWrite) {
                    Decode_Row(command, data, bytes, voxelRow, [&](int x, unsigned index, int) {
                        dest[x] = static_cast<unsigned short>(palette[shades[alpha[x]] | index] | command.tint);
                    });
                } else {
                    Decode_Row(command, data, bytes, voxelRow, [&](int x, unsigned index, int z) {
                        if (!flat && (equal ? z > depth[x] : z >= depth[x])) return;
                        const auto source=static_cast<unsigned short>(palette[shades[alpha[x]] | command.Light_Index(index)]);
                        const auto lit=command.lightStride ? command.Apply_Light(source,
                            &bytes[command.Light_Byte(x,y)],index,alpha[x]!=0,published.water.daylight) : source;
                        dest[x] = static_cast<unsigned short>(lit | command.tint);
                        if (command.depthWrite) depth[x] = static_cast<unsigned short>(z);
                    });
                }
                continue;
            }
            const unsigned distance = warp ? data.firstColumn : 0;
            auto* sun=publishedSun.Receiver(pixels,command,y);
            Decode_Scene_Row(command, data, bytes, voxelRow, y, dest, pitch, cursor,
                [&](int x, unsigned index, int z, const unsigned char* sample = nullptr) {
                auto& depth = published.depth[offset + x];
                if ((!Is_Terrain(command.mode) || Has_Terrain_Depth(command.mode)) &&
                    !Passes_Depth(command.mode, z, depth)) return;
                const unsigned a = published.alpha[offset + x];
                if (checkAlpha && a >= 256) return;
                if (sun) dest[x]=MergeSun565(dest[x],command.tint,index,sun+x);
                else dest[x] = Resolve_Color(command, published.tables, index, a, dest[x + distance]);
                if (command.depthWrite) depth = static_cast<unsigned short>(
                    sample ? data.baseZ - static_cast<signed char>(*sample) : z);
            });
        }
    }
    return true;
}

bool Replay_Sidebar_Hud(const SidebarHudPass& pass, const Surface& surface, const Point2D& shift)
{
    const SpriteLockScope suppress(&surface);
    const auto screenBounds = pass.bounds + shift;
    auto* pixels = static_cast<unsigned short*>(surface.Lock(screenBounds.Top_Left()));
    if (!pixels) return false;
    // Resolving a partial access may paint whole runs beyond the access.
    batch.sidebar.Damage(&surface, screenBounds);
    const auto pitch = surface.Stride() / sizeof(*pixels);
    const auto replay = [&](const SidebarHudShapes& shapes) {
        const auto* bytes = reinterpret_cast<const unsigned char*>(shapes.bytes.data());
        for (const auto& command : shapes.commands) {
            const auto* palette = Is_Hud_Art(command) && !Is_Blend(command.mode)
                ? shapes.tables.data() + command.paletteOffset : nullptr;
            const auto x = command.x - pass.bounds.X;
            const auto top = command.y - pass.bounds.Y;
            for (int y = 0; y < command.height; ++y) {
                auto* dest = pixels + (top + y) * pitch + x;
                const auto& row = shapes.rows[Row_Index(command, y)];
                if (Is_Color_Mask(command.mode)) {
                    Replay_Mask_Row(dest, bytes, row, command);
                    continue;
                }
                // Unlit sidebar art uses a private palette. Skip lighting,
                // blending and the destination read for each opaque pixel.
                // Decode_Row still handles clipping and transparent runs.
                if (palette) {
                    Decode_Row(command, row, bytes, nullptr, [&](int column, unsigned index, int) {
                        dest[column] = static_cast<unsigned short>(palette[index] | command.tint);
                    });
                    continue;
                }
                Decode_Row(command, row, bytes, nullptr, [&](int column, unsigned index, int) {
                    dest[column] = Resolve_Color(command, shapes.tables, index, 0, dest[column]);
                });
            }
        }
    };
    if (pass.panels) for (const auto& run : pass.panels->runs) if (run) replay(*run);
    if (pass.shapes) replay(*pass.shapes);
    if (pass.shapes && pass.shapes->buttonArt) replay(*pass.shapes->buttonArt);
    if (pass.header) pass.header->Replay(pixels, static_cast<int>(pitch), pass.bounds.Top_Left());
    if (pass.animation) pass.animation->Replay(pixels, static_cast<int>(pitch), pass.bounds.Top_Left());
    if (pass.map.Is_Valid()) {
        auto* dest = pixels + (pass.map.Y - pass.bounds.Y) * pitch + (pass.map.X - pass.bounds.X);
        pass.radar.Replay(dest, static_cast<int>(pitch));
        if (pass.overlays) pass.overlays->Replay(dest, static_cast<int>(pitch));
    }
    if (pass.gradients)
        pass.gradients->Replay(pixels, int(pitch), pass.bounds.Top_Left() - pass.radarOrigin);
    if (pass.view.Is_Valid()) {
        // Paint both outlines last, in the same order as the software path.
        pass.View_Edges([&](const Rect& edge) {
            auto* start = pixels + (edge.Y - pass.bounds.Y) * pitch + (edge.X - pass.bounds.X);
            for (int y = 0; y < edge.Height; ++y) std::fill_n(start + y * pitch, edge.Width, pass.ink);
        });
    }
    surface.Unlock();
    return true;
}

void Trim_Published_Hud()
{
    if (published.hudStart < published.commands.size() || published.publication.Detached()) {
        if (!published.hudStart && !published.commands.empty()) published.Restore_Color();
        published.Drop_Sidebar();
    }
}

template<class Row>
bool Hits_Hud(const Coverage<Row>* region, const Rect& bounds)
{
    return bounds.Is_Valid() && (!region || Overlaps(Rect_Coverage(bounds), *region));
}

bool Materialize_Radar_Gradients()
{
    if (!radarSource.lines) return true;
    const auto* surface = radarSource.surface;
    const SpriteLockScope suppress(surface);
    const auto origin = radarSource.lines->bounds.Top_Left();
    auto* pixels = static_cast<unsigned short*>(surface->Lock(origin));
    if (!pixels) return false;
    radarSource.lines->Replay(pixels, surface->Stride() / 2, origin);
    surface->Unlock();
    radarSource = {};
    return true;
}

bool Materialize_Sidebar_Source()
{
    if (!sidebarPips) return true;
    if (sidebarPips->bounds.Is_Valid() &&
        !Replay_Sidebar_Hud(*sidebarPips, *sidebarPips->target, {0, 0})) return false;
    sidebarPips.reset();
    return true;
}

// A map update or legacy write must not bake unrelated slots into the base.
// Walk only retained panel runs, backwards to include earlier dependencies
// of translucent art, then replay the selected runs in painter's order.
bool Resolve_Panels(Rect area)
{
    if (!sidebarPips || !sidebarPips->panels || !area.Is_Overlapping(sidebarPips->panels->bounds)) return true;
    auto& pass = *sidebarPips;
    const auto n = pass.panels->runs.size();
    std::array<bool, SidebarPanels::Limit> hit{};
    bool any = false;
    for (auto i = n; i-- > 0;) {
        const auto& run = pass.panels->runs[i];
        if (run && area.Is_Overlapping(run->bounds)) {
            any = hit[i] = true;
            area = Hud_Union(area, run->bounds);
        }
    }
    if (!any) return true;
    try {
        if (pass.panels.use_count() != 1) pass.panels = std::make_shared<SidebarPanels>(*pass.panels);
    } catch (const std::bad_alloc&) {
        return Materialize_Sidebar_Source();
    }
    bool complete = true;
    for (std::size_t i = 0; i < n; ++i) {
        if (!hit[i]) continue;
        auto& run = pass.panels->runs[i];
        SidebarHudPass layer;
        layer.shapes = run;
        layer.bounds = run->bounds;
        if (!Replay_Sidebar_Hud(layer, *pass.target, {0, 0})) {
            complete = false;
            break;
        }
        run.reset();
    }
    pass.panels->Compact();
    if (pass.panels->runs.empty()) pass.panels.reset();
    pass.Update_Bounds();
    return complete;
}

bool Resolve_Sidebar_Area(const Rect& region)
{
    const bool shapes = sidebarPips->shapes && sidebarPips->shapes->Hits_Controls(region);
    const auto radar = sidebarPips->Radar_Bounds();
    const bool view = radar.Is_Valid() && region.Is_Overlapping(radar);
    // The framed map lies above the activation animation. Resolve its
    // underlay first, without touching the separate header on a map update.
    const auto hits = [&](const auto& part) {
        return part && (region.Is_Overlapping(part->bounds) || (view && radar.Is_Overlapping(part->bounds)));
    };
    const bool header = hits(sidebarPips->header), animation = hits(sidebarPips->animation);
    if (!Resolve_Panels(region) || (view && !Resolve_Panels(radar)) ||
        (header && sidebarPips && !Resolve_Panels(sidebarPips->header->bounds)) ||
        (animation && sidebarPips && !Resolve_Panels(sidebarPips->animation->bounds))) return false;
    if (shapes && sidebarPips) {
        const auto& controls = *sidebarPips->shapes;
        if (controls.meter.Is_Valid() && !Resolve_Panels(controls.meter)) return false;
        if (sidebarPips && controls.buttons.Is_Valid() && !Resolve_Panels(controls.buttons)) return false;
    }
    if (!sidebarPips) return true;
    auto& pass = *sidebarPips;
    if (shapes || view || header || animation) {
        SidebarHudPass layer;
        if (shapes) layer.shapes = pass.shapes;
        if (header) layer.header = pass.header;
        if (animation) layer.animation = pass.animation;
        if (view) {
            layer.overlays = pass.overlays;
            layer.gradients = pass.gradients;
            layer.radarOrigin = pass.radarOrigin;
            layer.radar = pass.radar;
            layer.map = pass.map;
            layer.view = pass.view;
            layer.ink = pass.ink;
        }
        layer.Update_Bounds();
        if (!Replay_Sidebar_Hud(layer, *pass.target, {0, 0})) return false;
        if (shapes) pass.shapes.reset();
        if (header) pass.header.reset();
        if (animation) pass.animation.reset();
        if (view) {
            pass.overlays.reset();
            pass.gradients.reset();
            pass.radar = {};
            pass.map = pass.view = Rect(0, 0, 0, 0);
        }
        pass.Update_Bounds();
    }
    if (!pass.bounds.Is_Valid()) sidebarPips.reset();
    return true;
}

bool Materialize_Sidebar_Copy()
{
    Retire_Sidebar_Endpoints();
    if (!sidebarCopy.pass) return true;
    if (!Replay_Sidebar_Hud(*sidebarCopy.pass, *sidebarCopy.target, sidebarCopy.shift)) return false;
    YR_VXL_ADD(sidebar_materialized, 1);
    const auto bounds = sidebarCopy.Bounds();
    const ScenePlaneRect edit{unsigned(bounds.X), unsigned(bounds.Y),
        unsigned(bounds.X + bounds.Width), unsigned(bounds.Y + bounds.Height)};
    if (bounds.Is_Overlapping(published.worldCopy)) published.visibleDamage.Include(edit);
    published.colorPatches.Add(published.changes.color, edit);
    sidebarCopy = {};
    Trim_Published_Hud();
    return true;
}

template<class Row>
bool Materialize_Published(const Surface* surface, const Coverage<Row>* region, const char* caller)
{
    if (surface != published.surface) return true;
    if (published.window.active && Hits_Hud(region, published.window.world) && !published.Restore_Color())
        return false;
    if (published.commands.empty()) return true;
    // A separate present can consume GPU damage before the next tactical
    // copy. Keep visible CPU edits under the same mouse mutex as replay.
    if (!region) published.visibleDamage = {0, 0, published.width, published.height};
    // Visible writes outside the tactical copy (for example the sidebar) also
    // belong to the next submitted base, even when they miss all sprite bounds.
    if (region) {
        const auto& r = region->bounds;
        if (r.x >= 0 && r.y >= 0 && r.width > 0 && r.height > 0 &&
            unsigned(r.x) + unsigned(r.width) <= published.width &&
            unsigned(r.y) + unsigned(r.height) <= published.height) {
            const ScenePlaneRect edit{unsigned(r.x), unsigned(r.y),
                unsigned(r.x + r.width), unsigned(r.y + r.height)};
            if (published.worldCopy.Is_Overlapping({r.x, r.y, r.width, r.height}))
                published.visibleDamage.Include(edit);
            published.colorPatches.Add(published.changes.color, edit);
        } else {
            published.changes.color = {0, 0, published.width, published.height};
            published.visibleDamage = published.changes.color;
        }
    }
    const bool barRead = published.bar && Hits_Hud(region, published.bar->art.bounds);
    std::size_t firstCandidate = 0;
    if (region && !barRead && published.worldCopy.Is_Valid() && !Overlaps(*region, Rect_Coverage(published.worldCopy))) {
        // The published HUD is an independent suffix with its own immutable
        // source. A partial sidebar write only needs that suffix in the base.
        if (published.commands.size() <= published.hudStart) return true;
        // World commands (including the checked warp footprint) are inside
        // worldCopy. An attached command bar can also occupy the prefix.
        if (!published.bar) firstCandidate = published.hudStart;
        if (sidebarCopy.target == surface && !sidebarCopy.pending && sidebarCopy.pass &&
            !sidebarCopy.Bounds().Is_Overlapping(published.worldCopy)) {
            if (!Hits_Hud(region, sidebarCopy.Bounds())) return true;
            const auto commands = published.commands.size() - published.hudStart;
            if (Materialize_Sidebar_Copy()) {
                const auto& r = region->bounds;
                const GpuReplayAccess access{caller, r.x, r.y, r.width, r.height};
                FrameCost::Add(FrameCost::SidebarReplays);
                FrameCost::Add(FrameCost::ReplayCommands, static_cast<unsigned>(commands));
                Trace_Gpu_Path("replay_sidebar", "region", commands, 0, 0, &access);
                return true;
            }
            // A failed HUD lock still needs the ordered full replay below.
        }
    }
    if (region && !barRead && std::none_of(published.commands.begin() + firstCandidate, published.commands.end(), [&](const auto& command) {
            if (command.mode == SceneRasterMode::WaterWake || command.mode == SceneRasterMode::LocalLight || command.No_Software_Pixels()) return false;
            if (Is_Warp(command.mode)) {
                const auto phase = published.rows[command.firstRow].firstColumn;
                return Overlaps(Rect_Coverage(Warp_Access(Bounds(command), *surface, phase)), *region);
            }
            auto coverage = Rect_Coverage(Bounds(command));
            if (Is_Terrain(command.mode)) coverage.rows = published.rows.data() + command.firstRow;
            return Overlaps(coverage, *region);
        })) return true;

    const SpriteLockScope suppress(surface);
    if (auto* pixels = static_cast<unsigned short*>(surface->Lock())) {
        const auto r = region ? region->bounds : TerrainRect{0, 0, surface->Get_Width(), surface->Get_Height()};
        const GpuReplayAccess access{caller, r.x, r.y, r.width, r.height};
        if (!Replay_Published(pixels, surface->Stride() / 2, region ? "region" : "unbounded", published, &access)) {
            surface->Unlock();
            return false;
        }
        surface->Unlock();
        // Published commands include the HUD. Retire this placement once,
        // or a subsequent lock would blend transparent overlays twice.
        if (sidebarCopy.target == surface && !sidebarCopy.pending) sidebarCopy = {};
        published.bar.reset();
        published.Clear_Commands(true);
        return true;
    }
    return false;
}

// A tiny CPU access often hits only the transparent fringe of a clipped SHP.
// Test immutable index data only, never live color/Z, ordered aliases or VXL.
// This narrows the initial hits only. A later overlapping draw still pulls in
// all of its ordinary predecessors, including shared depth and mirrored copies.
static bool Transparent_Sprite_Area(const PendingDraw& draw, const ReplayBox& box, int x, int y)
{
    const auto& c = draw.command;
    if (!draw.target.depth || draw.voxel || draw.target.surface == batch.Mirror(draw).surface ||
        (c.mode != SceneRasterMode::IndexedSprite && c.mode != SceneRasterMode::LitSprite &&
            c.mode != SceneRasterMode::ShadowSprite && !Is_Blend(c.mode)) ||
        c.voxelSlot != SpriteRasterCommand::NoVoxel || c.Ordered_RLE() || Is_Hud_Art(c) ||
        (c.tint & 0x80000000u)) return false;

    const int left = (std::max)(x, box.left) - x;
    const int right = (std::min)(x + c.width, box.right) - x;
    const int top = (std::max)(y, box.top) - y;
    const int bottom = (std::min)(y + c.height, box.bottom) - y;
    if (std::size_t(c.firstRow) + bottom > batch.rows.size()) return false;

    // Bound extra work per candidate even on long, heavily clipped RLE rows.
    // A raw row costs only the requested span. RLE uses the replay decoder,
    // including skip overshoot and the separate pan offset of a Z shape.
    unsigned budget = 64;
    const auto bytes = batch.bytes.size() * sizeof(unsigned);
    for (int row = top; row < bottom; ++row) {
        const auto& r = batch.rows[c.firstRow + row];
        if (!r.rleSize || std::size_t(r.rleOffset) + r.rleSize > bytes) return false;
        const auto* source = reinterpret_cast<const unsigned char*>(batch.bytes.data()) + r.rleOffset;
        if (c.mode == SceneRasterMode::IndexedSprite ||
            (r.pixelCount && (c.mode == SceneRasterMode::ShadowSprite || Is_Blend(c.mode)))) {
            const auto span = unsigned(right - left);
            if (span > budget || unsigned(right) > r.rleSize) return false;
            budget -= span;
            for (int i = left; i < right; ++i)
                if (source[i]) return false;
        } else {
            if (r.rleSize > budget || r.leadSkip < 0) return false;
            budget -= r.rleSize;
            bool hit = false;
            Decode_RLE(c, r, [source](unsigned i) { return source[i]; },
                [&](int i, unsigned, int) { hit |= i >= left && i < right; });
            if (hit) return false;
        }
    }
    return true;
}

// Called with the presentation mutex after a software access. Never release
// a sidebar placement or a parked menu region that still needs resolving.
static void Retire_Software_Overlays(const Surface* surface)
{
    if (!sidebarCopy.pass && sidebarDestination == surface) {
        sidebarDestination = nullptr;
        sidebarOrigin = nullptr;
    }
    if (pauseBase.owner == surface && !pauseBase.remaining.Is_Valid()) pauseBase.Reset();
}

template<class Row>
bool Materialize(const Surface* surface, const Coverage<Row>* region, const char* caller, bool transfer = false)
{
    if (!surface) return true;
    // Renderer selection governs new capture, not outstanding CPU pixels.
    // Keep the disabled steady state allocation/lock free; these constant
    // time endpoint checks also cover a completed, unmaterialized frame.
    const bool checkPublication = Scene_Enabled() || Sprite_Raster_In_Flight() || Published_Endpoint(surface);
    if (!checkPublication &&
        surface != radarSource.surface && (!sidebarPips || surface != sidebarPips->target) &&
        !batch.base.Tracks(surface) && !batch.MayTouch(surface)) return true;
    if (!batch.frameActive) Sync_Producer_World();
    auto& base = batch.base;
    if (!transfer && base.deferred && base.Tracks(surface) && Hits_Hud(region, base.copiedView)) {
        if (region) {
            const auto& r = region->bounds;
            base.deferred.Inspect(surface == base.tile, Intersect(base.copiedView, {r.x, r.y, r.width, r.height}));
        } else base.deferred.Restore();
    }
    if (checkPublication && surface == VisibleSurface) {
        const SpritePresentScope guard(surface);
        // Without the mutex we cannot even determine whether the base is complete.
        if (!guard) return false;
        if (published.incomplete.Is_Valid() && published.surface == surface &&
            (Hits_Hud(region, published.incomplete) ||
                (published.bar && Hits_Hud(region, published.bar->art.bounds)))) return false;
        if (surface == pauseBase.owner && Hits_Hud(region, pauseBase.remaining)) pauseBase.Resolve();
        if (surface == sidebarCopy.target) {
            if (region) {
                const auto& r = region->bounds;
                sidebarCopy.Damage({r.x, r.y, r.width, r.height});
            } else sidebarCopy.changed = sidebarCopy.copied;
        }
        if (!Materialize_Published(surface, region, caller)) return false;
        if (surface == sidebarCopy.target && Hits_Hud(region, sidebarCopy.Bounds()) &&
            !Materialize_Sidebar_Copy()) return false;
        // A successful CPU read has consumed the old renderer's last
        // publication. Never retire a partial window or an outstanding loan.
        if (!Scene_Enabled() && Game_Display_Owner()) {
            if (published.surface == surface && !published.window.active && published.commands.empty() &&
                !published.incomplete.Is_Valid() && !published.publication.Detached()) Retire_Publication();
            Retire_Software_Overlays(surface);
        }
    }
    if (surface == radarSource.surface && Hits_Hud(region, radarSource.lines->bounds) &&
        !Materialize_Radar_Gradients()) return false;
    if (sidebarPips && surface == sidebarPips->target && Hits_Hud(region, sidebarPips->bounds)) {
        if (region && (sidebarPips->panels || sidebarPips->header || sidebarPips->animation)) {
            const auto& r = region->bounds;
            if (!Resolve_Sidebar_Area({r.x, r.y, r.width, r.height})) return false;
        } else if (!Materialize_Sidebar_Source()) return false;
    }
    if (!batch.MayTouch(surface)) return true;
    const auto replay = [&](ReplayRange selected) {
        const auto* reason = region ? "region" : "unbounded";
        if (!Gpu_Path_Output()) return Replay_Selected(selected, reason);
        const auto r = region ? region->bounds : TerrainRect{0, 0, surface->Get_Width(), surface->Get_Height()};
        const GpuReplayAccess access{caller, r.x, r.y, r.width, r.height};
        return Replay_Selected(selected, reason, &access);
    };
    // MayTouch already matched the sole tracked destination. A whole-surface
    // read then needs every command, without inspecting individual coverage.
    if (!region && !batch.targets.mixed && !batch.targets.second) {
        return replay({batch.pending.size()});
    }
    FrameCost::Timer selection(FrameCost::ReplaySelect);
    ReplayRange selected;
    ReplayBox box;
    if (region) box.Include(region->bounds);
    const bool tinyAccess = region && !region->rows && region->bounds.width <= 8 && region->bounds.height <= 8;
    for (auto& pending : batch.pending) {
        if (pending.target.surface != surface && batch.Mirror(pending).surface != surface) continue;
        const auto& c = pending.command;
        if (c.No_Software_Pixels()) continue;
        if (region && !Is_Warp(c.mode)) {
            const Rect bounds = Bounds_On(pending, surface);
            if (!box.Hits(bounds.X, bounds.Y, c.width, c.height)) continue;
            // Keep the exact opaque rows for terrain and expanded warp reads.
            if (!region->rows && !Is_Terrain(c.mode)) {
                if (c.width > 0 && c.height > 0 && region->bounds.width > 0 && region->bounds.height > 0 &&
                    !(tinyAccess && Transparent_Sprite_Area(pending, box, bounds.X, bounds.Y)))
                    selected.Include(pending);
                continue;
            }
        }
        const auto area = Coverage_On(pending, surface);
        if (area.bounds.width > 0 && (!region || Overlaps(*region, area))) selected.Include(pending);
    }
    selection.Stop();
    return !selected.count || replay(selected);
}

bool Materialize(const Surface* surface, const Rect* region, const char* caller)
{
    const auto coverage = Rect_Coverage(region ? *region : Rect(0, 0, 0, 0));
    return Materialize(surface, region ? &coverage : nullptr, caller);
}

// A scanline fits within one revolution. The two rings can wrap at
// different pixels, so copy each one as at most two contiguous spans.
template<class Buffer>
void Copy_Plane_Row(unsigned short* out, const Buffer& ring, const unsigned short* row, unsigned width,
    unsigned x, unsigned y, ScenePlaneDamage& dirty, ScenePlanePatches& patches, ScenePlaneRect* content = nullptr)
{
    const auto end = ring.Get_Buffer_End();
    const auto available = (end - reinterpret_cast<RasterBufferAddress>(row)) / sizeof(*row);
    const auto first = (std::min)(static_cast<std::size_t>(width), static_cast<std::size_t>(available));
    Replace_Span(out, row, static_cast<unsigned>(first), x, y, dirty, patches, content);
    if (first < width) {
        const auto* start = reinterpret_cast<const unsigned short*>(ring.Wrap_Overflow(end));
        Replace_Span(out + first, start, width - static_cast<unsigned>(first),
            x + static_cast<unsigned>(first), y, dirty, patches, content);
    }
}

std::size_t Neutral_Alpha_Prefix(const unsigned short* pixels, std::size_t count)
{
    return YR::Simd::PlanePrefix<127>(pixels, count);
}

// Check only mapped values, including a wrap within a row. Borrowed pointers
// allow unannounced writes, so fill history alone cannot prove a constant.
template<class Ring, class Prefix>
int Constant_Rows(const Ring& ring, RasterBufferAddress first, const Rect& planes, Prefix prefix)
{
    const auto end = ring.Get_Buffer_End();
    const auto pitch = ring.Get_Buffer_Width();
    const auto columns = std::size_t(planes.Width);
    const auto count = columns * (columns == pitch ? planes.Height : 1);
    int rows = 0;
    do {
        const auto span = (std::min)(count, std::size_t(end - first) / sizeof(unsigned short));
        auto clear = prefix(reinterpret_cast<const unsigned short*>(first), span);
        if (clear == span && span < count) {
            clear += prefix(reinterpret_cast<const unsigned short*>(ring.Wrap_Overflow(end)), count - span);
        }
        rows += static_cast<int>(clear / columns);
        if (clear != count || rows == planes.Height) break;
        first = ring.Wrap_Overflow(first + pitch * sizeof(unsigned short));
    } while (true);
    return rows;
}

int Clear_Depth_Rows(RasterBufferAddress first, const Rect& planes)
{
    return Constant_Rows(*DepthBuffer, first, planes, Clear_Depth_Prefix);
}

// Bits describe the CPU base only. Deferred depth writes stay in the ordered
// GPU stream. Recheck borrowed pages here, even if Pan saw no writers earlier.
void Publish_Depth(PublishedScene& scene, RasterBufferAddress first, const Rect& planes)
{
    auto& content = scene.depthContent;
    auto& damage = scene.changes.depth;
    const auto& mapped = scene.mapped;
    const int pitch = DepthBuffer->Get_Buffer_Width();
    const auto previous = scene.depth.empty() ? 0 : scene.depthBands;
    scene.depthBands = 0;
    const unsigned bandHeight = (unsigned(planes.Height) + 63) / 64;
    const unsigned bandWords = bandHeight * pitch;
    DepthRingWrites writes;
    const bool whole = planes.Width == pitch && planes.Height == DepthBuffer->Get_Buffer_Height();
    const bool watched = whole && writes.Read(*DepthBuffer);
    int clearRows;
    if (watched) {
        writes.Spans(*DepthBuffer, first, [&](const unsigned short* data, unsigned start, unsigned count) {
            if (Clear_Depth_Prefix(data, count) == count) return;
            const unsigned lo = start / bandWords, hi = (start + count - 1) / bandWords;
            scene.depthBands |= (~0ull << lo) & (~0ull >> (63 - hi));
        });
        if (!scene.depthBands && !writes.Empty()) DepthRingWrites::Reset_Far(*DepthBuffer);
        clearRows = scene.depthBands ? int(std::countr_zero(scene.depthBands) * bandHeight) : planes.Height;
    } else {
        clearRows = Clear_Depth_Rows(first, planes);
        // A dense CPU frame can become far again without a full Fill. Re-arm
        // on that transition only, never from a clipped or historical sample.
        if (whole && !scene.depth.empty() && clearRows == planes.Height)
            DepthRingWrites::Reset_Far(*DepthBuffer);
    }
    if (clearRows == planes.Height) {
        if (content.right) damage = {0, 0, scene.width, scene.height};
        scene.depth.clear();
        content = {};
        return;
    }
    if (scene.depth.empty()) scene.depth.assign(std::size_t(scene.width) * scene.height, 0xffffu);
    const auto copy = [&](int y) {
        const auto offset = std::size_t(mapped.Y + y) * scene.width + mapped.X;
        auto* row = Depth_Row(reinterpret_cast<unsigned short*>(first), pitch, y);
        Copy_Plane_Row(scene.depth.data() + offset, *DepthBuffer, row, planes.Width,
            mapped.X, mapped.Y + y, damage, scene.depthPatches, &content);
    };
    if (watched && (previous || !content.right)) {
        // Include the previous locations once to erase departed occluders.
        // The CPU snapshot stays complete for replay and device replacement.
        for (auto bits = previous | scene.depthBands; bits; bits &= bits - 1) {
            const unsigned start = std::countr_zero(bits) * bandHeight;
            const unsigned end = (std::min)(start + bandHeight, unsigned(planes.Height));
            for (unsigned y = start; y < end; ++y) copy(y);
        }
        const unsigned bottom = mapped.Y + std::bit_width(scene.depthBands) * bandHeight;
        content.bottom = (std::min)(content.bottom, bottom);
    } else {
        // An untracked or cropped ring, or the first transition from dense Z.
        const int oldTop = content.right ? int(content.top) - mapped.Y : clearRows;
        const int oldBottom = int(content.bottom) - mapped.Y;
        for (int y = (std::min)(clearRows, oldTop); y < planes.Height; ++y) {
            if (y >= clearRows || y < oldBottom) copy(y);
        }
    }
    content.top = (std::max)(content.top, unsigned(mapped.Y + clearRows));
    if (content.top >= content.bottom) content = {};
}

// Only whole-width rows are contiguous in logical order. A zero first
// address denotes the GPU mask, which has no CPU Alpha plane to inspect.
void Publish_Alpha(PublishedScene& scene, RasterBufferAddress first, const Rect& planes)
{
    const auto& mapped = scene.mapped;
    auto& damage = scene.changes.alpha;
    const bool fresh = scene.alpha.empty();
    const auto previous = fresh ? 0 : scene.alphaBands;
    scene.alphaBands = 0;
    const auto pitch = AlphaBuffer->Get_Buffer_Width();
    const unsigned bandHeight = (unsigned(planes.Height) + 63) / 64;
    const unsigned bandWords = bandHeight * pitch;
    RingWritePages pages;
    const bool watched = first && unsigned(planes.Width) == pitch && AlphaSurface::Read(*AlphaBuffer, pages);
    int neutralRows = planes.Height;
    if (watched) {
        const unsigned visible = pitch * planes.Height;
        const unsigned size = pitch * AlphaBuffer->Get_Surface()->Get_Height();
        pages.VisitSpans(AlphaBuffer->Get_Buffer_End(), size, first,
            [&](const unsigned short* data, unsigned start, unsigned length) {
                if (start >= visible) return;
                const unsigned n = (std::min)(length, visible - start);
                if (Neutral_Alpha_Prefix(data, n) == n) return;
                const unsigned lo = start / bandWords, hi = (start + n - 1) / bandWords;
                scene.alphaBands |= (~0ull << lo) & (~0ull >> (63 - hi));
            });
        if (scene.alphaBands) neutralRows = int(std::countr_zero(scene.alphaBands) * bandHeight);
    } else if (first) {
        neutralRows = Constant_Rows(*AlphaBuffer, first, planes, Neutral_Alpha_Prefix);
    }
    if (neutralRows == planes.Height) {
        // Keep invalidation across missed presents and later mask changes.
        if (!fresh) damage = {0, 0, scene.width, scene.height};
        scene.alpha.clear();
        return;
    }
    if (fresh) scene.alpha.assign(std::size_t(scene.width) * scene.height, 127);
    const auto copy = [&](int y) {
        const auto start = std::size_t(mapped.Y + y) * scene.width + mapped.X;
        auto* row = Alpha_Row(reinterpret_cast<unsigned short*>(first), pitch, y);
        Copy_Plane_Row(scene.alpha.data() + start, *AlphaBuffer, row, planes.Width,
            mapped.X, mapped.Y + y, damage, scene.alphaPatches);
    };
    if (watched && (fresh || previous)) {
        // Visit old bands once to erase samples that disappeared or moved.
        for (auto bits = previous | scene.alphaBands; bits; bits &= bits - 1) {
            const unsigned start = std::countr_zero(bits) * bandHeight;
            const unsigned end = (std::min)(start + bandHeight, unsigned(planes.Height));
            for (unsigned y = start; y < end; ++y) copy(y);
        }
    } else {
        // The first capture after a dense frame can still have old edits
        // anywhere, including the new neutral prefix.
        for (int y = fresh ? neutralRows : 0; y < planes.Height; ++y) copy(y);
    }
}

struct Publication {
    bool retained;
    bool sidebar;
    std::size_t leading;
    std::size_t first;
};

std::optional<Publication> Begin_Publication(Surface* dest, const Rect& destRect, const Surface* source,
    const Rect& sourceRect, PublishedScene& published)
{
    // The chrono cut snapshots the actual composite under a scoped lock.
    if (source == dest && batch.base.Tracks(source)) batch.base.deferred.Restore();
    const bool sameTarget = published.surface == dest &&
        published.width == static_cast<unsigned>(dest->Get_Width()) &&
        published.height == static_cast<unsigned>(dest->Get_Height());
    // Only leading terrain commands were already mapped, forwarded and
    // checked against this exact 1:1 visible copy. Never skip sprite planes.
    auto& history = batch.terrain;
    // A temporary shadow reference must not be recovered from, or become
    // part of, an immutable command prefix. The original TMP rows still reuse.
    const auto leading = dest == VisibleSurface && history.tile && source == history.composite && sourceRect == destRect &&
        Contains(sourceRect, history.view) ? history.Reusable_Commands(pendingSun.Active(source), prepareWorldPasses!=nullptr) : 0;
    const auto surviving = (std::min)(leading, history.publishedPrefix);
    if (dest == VisibleSurface) history.publishedPrefix = 0;
    const bool retained = published.Begin_Streams(sameTarget, destRect, history.Prefix(), surviving);
    if (published.bar) {
        const bool recovering = published.incomplete.Is_Valid() && published.surface == dest;
        if ((!retained && !recovering) || destRect != published.bar->owner) published.bar.reset();
        else published.bar->attached = false;
    }
    published.chrono.reset();
    published.render.Clear();
    published.voxels.clear();
    published.projections.clear();
    published.foreground = 0;
    published.foregroundLit = 0;
    published.terrain = published.commands.size();
    const bool sidebar = sidebarCopy.Can_Publish(dest, destRect);
    auto first = published.commands.size();
    if (!leading && !sidebar && !published.bar) {
        // Preserve the first match from the empty-frame check. Rejected
        // draws are not part of the retained terrain prefix.
        const auto window = FrameBounds(sourceRect);
        const auto it = std::find_if(batch.pending.begin(), batch.pending.end(), [&](const auto& pending) {
            return ECS::PublicationView::Contains(window, FrameBounds(Bounds_On(pending, source)));
        });
        if (it == batch.pending.end()) {
            published.Restore_Color();
            return std::nullopt;
        }
        first = (std::max)(first, std::size_t(it - batch.pending.begin()));
    }
    return Publication{retained, sidebar, leading, first};
}

// Read the live camera, shading controls and clock only on the game thread.
static WaterView Capture_World_Camera(const Rect& source, const Rect& dest, bool extension) noexcept
{
    auto camera = ECS::WorldSceneView::ForCopy(waterCamera, dest.X - source.X, dest.Y - source.Y);
    camera.daylight = sunLight.Tint();
    camera.surface = surfaceSettings;
    camera.cloudTime = cloudMotion.Seconds();
    const int minutes = (sunLight.enabled || sunLight.shadows) ? sunLight.ShadowMinutes() : 720;
    camera.sunStrength = weatherSun * std::clamp((420.f - std::abs(minutes-720)) / 120.f, 0.f, 1.f);
    if (extension || camera.surface.Ground() || camera.surface.Clouds() > 0 || camera.surface.metal > 0) {
        const auto ray = SunRay::At(minutes);
        camera.rayX = ray.x;
        camera.rayY = ray.y * 2.f;
    }
    return camera;
}

struct PlaneMapping {
    RasterBufferAddress depth, alpha;
    bool mask;
};

PlaneMapping Publish_Planes(Surface* dest, const Rect& destRect, const Rect& sourceRect,
    bool trackedColor, bool retained, PublishedScene& published)
{
    const auto width = static_cast<unsigned>(dest->Get_Width());
    const auto height = static_cast<unsigned>(dest->Get_Height());
    published.surface.store(dest, std::memory_order_relaxed);
    published.width = width;
    published.height = height;
    published.uploaded = false;
    published.worldCopy = destRect;
    published.visibleDamage = trackedColor ? ScenePlaneRect{} : ScenePlaneRect{0, 0, width, height};
    FrameCost::Timer planesCost(FrameCost::PublishPlanes);
    // Keep a complete snapshot for replay and device recovery. Only changed
    // spans are replaced, relative to the last submission (not the last tick).
    const auto& zBounds = DepthBuffer->Get_Bounds();
    const auto& aBounds = AlphaBuffer->Get_Bounds();
    const Rect planes = Intersect(Intersect(sourceRect,
        Rect(0, zBounds.Y, zBounds.Width, zBounds.Height)),
        Rect(0, aBounds.Y, aBounds.Width, aBounds.Height));
    auto& changes = published.changes;
    const Rect mapped(planes.X + destRect.X - sourceRect.X, planes.Y + destRect.Y - sourceRect.Y,
        planes.Width, planes.Height);
    const bool mask = published.shroud.Capture(planes, mapped);
    auto& content = published.depthContent;
    RasterBufferAddress mappedZ = 0, mappedA = 0;
    if (!retained) {
        changes = {};
        published.colorPatches.SetSize(width, height);
        published.depthPatches.SetSize(width, height);
        published.alphaPatches.SetSize(width, height);
    }
    // An old visible pointer can make both CPU copies agree while the GPU
    // still holds the previous color. The tactical surfaces outlive the
    // retained prefix (budget exhaustion, unmapped draws or invalidation).
    if (!trackedColor || !retained || (TileSurface && pixelBorrows.Exposed(dest))) {
#ifdef YR_ZEP_BENCHMARK
        // Independent causes: a replacement can also have an escaped pixel
        // alias. Count only this conservative full-color assignment.
        YR_VXL_ADD(color_full_untracked, !trackedColor);
        YR_VXL_ADD(color_full_unretained, !retained);
        YR_VXL_ADD(color_full_exposed, TileSurface && pixelBorrows.Exposed(dest));
#endif
        changes.color = {0, 0, width, height};
    }
    if (!retained || published.outsideMapping || !planes.Is_Valid() ||
        published.mapped.X != mapped.X || published.mapped.Y != mapped.Y ||
        published.mapped.Width != mapped.Width || published.mapped.Height != mapped.Height) {
        published.depth.clear();
        published.depthBands = 0;
        published.alphaBands = 0;
        content = {};
        published.alpha.clear();
        changes.depth = changes.alpha = {0, 0, width, height};
    }
    published.mapped = mapped;
    published.outsideMapping = false;
    if (planes.Is_Valid()) {
        const auto firstZ = DepthBuffer->Get_Buffer_Offset({planes.X, planes.Y - zBounds.Y});
        const auto firstA = mask ? 0 : AlphaBuffer->Get_Buffer_Offset({planes.X, planes.Y - aBounds.Y});
        if (firstZ && (mask || firstA)) {
            mappedZ = firstZ;
            mappedA = firstA;
            Publish_Depth(published, firstZ, planes);
            Publish_Alpha(published, firstA, planes);
        } else {
            published.depth.clear();
            published.depthBands = 0;
            published.alphaBands = 0;
            content = {};
            published.alpha.clear();
            changes.depth = changes.alpha = {0, 0, width, height};
        }
    }

    return {mappedZ, mappedA, mask};
}

static void Publish_Inputs(PublishedScene& published)
{
    auto prefix = batch.terrain.Prefix();
    // Begin_Streams independently validated the immutable inputs. A replay
    // or an outstanding consumer always requires fresh mutable planes.
    const auto prior = published.prefix;
    // A later allocation can fail before the new snapshot is published.
    published.prefix.rowSnapshotId = published.prefix.previousRowSnapshotId = 0;
    published.prefix.snapshotRows = published.prefix.matchingRows = 0;
    published.prefix.tableSnapshotId = 0;
    published.prefix.snapshotTables = 0;
    if (batch.tables.empty() && (requestRgb888 || PaletteBank888::Active())) batch.indexed.BindBase(batch.tables);
    static const bool tableCache = Enabled("YR_X64_GPU_TABLE_CACHE");
    published.PublishInputs(batch.rows, batch.bytes, batch.tables, batch.indexed, prior, prefix, tableCache);
    published.prefix = prefix;
}

// The atlas and its slot hints live for exactly one publication. Never
// carry a hint past an atlas switch without checking the new lower bound.
struct PublicationVoxels {
    VoxelWindow window;
    unsigned firstSlot{};
    std::array<unsigned, VoxelPose::Buckets> slots{};
    VoxelGloss gloss{};

    explicit PublicationVoxels(const PublishedScene& published)
    {
        const auto& view = published.water;
        if (view.surface.metal > 0 && view.sunStrength > 0) {
            // Rotate the ground-space sun into the 30-degree camera basis.
            const float x = -view.rayX, y = -0.5f*view.rayY - 0.8660254f, z = 0.5f - 0.8660254f*view.rayY;
            const float hz = z + std::sqrt(x*x+y*y+z*z);
            const float inv = 1.f/std::sqrt(x*x+y*y+hz*hz);
            gloss = {x*inv,y*inv,hz*inv,view.surface.metal*view.sunStrength};
        }
    }

    void Bind(SpriteRasterCommand& command, const Rect& bounds,
        const std::shared_ptr<const OwnedVoxelProjection>& owned, bool lightsPending,
        int zOrigin, PublishedScene& published)
    {
        const auto& pose = *owned;
        const auto& input = pose.projection;
        const auto highlight = command.mode == SceneRasterMode::Voxel ? gloss : input.gloss;
        auto incident = input.incident;
        // Sample once for the complete pose, before any GPU projection
        // splits. Never alter the cached body or its shadow contour.
        if (lightsPending && command.mode == SceneRasterMode::Voxel) {
            const int row = command.height / 2;
            const int x = bounds.X + command.width / 2;
            const int y = bounds.Y + row;
            const int depth = published.rows[command.firstRow + row].baseZ;
            const auto rise = std::int16_t(DepthBuffer->Get_Scroll_Delta(y - zOrigin) - depth);
            const auto light = localLights.Incident(x, y, rise);
            // Three unit basis rows can amplify length by at most sqrt(3).
            // Sub-half-step signals cannot change a VPL lookup. Leave
            // these poses eligible for the static UseBuffer cache.
            if (light.x*light.x + light.y*light.y + light.z*light.z >= 0.08f)
                incident = light;
        }
        // Keep position, Z gradients, shade tables and draw order per
        // instance. Only the projected index plane is shared. A pass that
        // switches atlases cannot address slots from an earlier window.
        auto& hint = slots[VoxelPose::Bucket(input, input.shadowRadius)];
        unsigned slot = hint - 1;
        if (slot < firstSlot || slot >= published.voxels.size() ||
            published.voxels[slot] != owned || published.projections[slot].gloss != highlight ||
            !VoxelPose::SameLight(published.projections[slot].incident, incident)) {
            slot = unsigned(published.voxels.size());
            if (!window.Append(pose.layerCount, pose.rawSize)) {
                firstSlot = slot;
                window = {};
                window.Append(pose.layerCount, pose.rawSize);
            }
            hint = slot + 1;
            published.voxels.push_back(owned);
            auto& projection = published.projections.emplace_back(input);
            projection.gloss = highlight;
            projection.incident = incident;
        }
        command.Bind_Voxel(slot, pose.x, pose.y);
    }
};

// Resolve native addresses synchronously. Only copied samples and damage
// regions are published. A shroud mask supersedes the native alpha plane.
struct PublicationRings {
    PlaneMapping mapping;
    ECS::PublicationPlanes planes;
    const Rect zBounds, aBounds;

    explicit PublicationRings(PlaneMapping initial)
        : mapping(initial), planes{initial.depth != 0, initial.alpha != 0, initial.mask},
          zBounds(DepthBuffer->Get_Bounds()), aBounds(AlphaBuffer->Get_Bounds()) {}

    void Capture(const SpriteRasterCommand& command, const ReplayTarget& target, PublishedScene& published)
    {
        const auto& mapped = published.mapped;
        const bool inside = ECS::PublicationView::Contains(FrameBounds(mapped), FrameBounds(Bounds(command)));
        if (!inside) published.outsideMapping = true;
        const auto matches = [&](const auto& buffer, RasterBufferAddress origin,
            const unsigned short* samples, int stride, int width) {
            if (!inside || stride != width) return false;
            const auto offset = std::size_t(command.y - mapped.Y) * width + (command.x - mapped.X);
            return reinterpret_cast<RasterBufferAddress>(samples) ==
                buffer.Wrap_Overflow(origin + offset * sizeof(unsigned short));
        };
        const bool sameZ = planes.directDepth &&
            matches(*DepthBuffer, mapping.depth, target.depth, target.depthStride, zBounds.Width);
        const bool sameA = planes.directAlpha &&
            matches(*AlphaBuffer, mapping.alpha, target.alpha, target.alphaStride, aBounds.Width);
        if (planes.directDepth && !sameZ) published.depthBands = 0;
        if (planes.directAlpha && !sameA) published.alphaBands = 0;
        planes.Observe(sameZ, sameA);
        const bool copyZ = planes.CopyDepth(), copyA = planes.CopyAlpha();
        if (!copyZ && !copyA) return;
        const auto width = published.width;
        const auto area = std::size_t(width) * published.height;
        // A noncanonical command can still reference a live, non-far Z span.
        if (copyZ && published.depth.empty()) published.depth.assign(area, 0xffffu);
        if (copyA && published.alpha.empty()) published.alpha.assign(area, 127);
        for (int y = 0; y < command.height; ++y) {
            const auto start = static_cast<std::size_t>(command.y + y) * width + command.x;
            if (copyZ) {
                auto* depth = Depth_Row(target.depth, target.depthStride, y);
                Copy_Plane_Row(published.depth.data() + start, *DepthBuffer, depth, command.width,
                    command.x, command.y + y, published.changes.depth, published.depthPatches, &published.depthContent);
            }
            if (copyA) {
                auto* alpha = Alpha_Row(target.alpha, target.alphaStride, y);
                Copy_Plane_Row(published.alpha.data() + start, *AlphaBuffer, alpha, command.width,
                    command.x, command.y + y, published.changes.alpha, published.alphaPatches);
            }
        }
    }
};

// An adopted block is new output, never proof of an old GPU command id.
// Begin_Publication already verified the complete 1:1 mapping and excluded
// transient sun receivers. The pending stream remains intact for CPU replay.
static std::size_t Publish_Pan_Commands(const Publication& plan, PublishedScene& scene)
{
    auto& history = batch.terrain;
    const auto proven = std::exchange(history.recordedTiles, std::size_t{});
    auto& input = batch.panCommands;
    if (!proven || !plan.leading || plan.first || !scene.commands.empty() || input.classified ||
        !input.Matches(history, batch.world, batch.capture) ||
        history.rows < input.rows || history.bytes < input.words || history.tables < input.tables) return 0;
    const auto count = (std::min)({plan.leading, proven, input.commands.size()});
    input.commands.resize(count);
    if (scene.commands.capacity() <= TerrainPanCommands::MaxCapacity &&
        input.commands.capacity() >= batch.pending.size()) {
        scene.commands.swap(input.commands);
        terrainPanTotals.moved += count;
    } else {
        // Keep a larger destination allocation rather than swap it away and
        // immediately grow a second copy to fit a large foreground.
        scene.commands.insert(scene.commands.end(), input.commands.begin(), input.commands.end());
        input.commands.clear();
    }
    scene.terrain = count;
    terrainPanTotals.accepted += count;
    return count;
}

void Publish_Commands(const Surface* source, const Rect& sourceRect, const Rect& destRect,
    const Publication& plan, PlaneMapping mapping, PublishedScene& published)
{
    FrameCost::Timer commandsCost(FrameCost::PublishCommands);
    Publish_Inputs(published);
    const auto reuse = published.commands.size();
    if (reuse) FrameCost::Add(FrameCost::TerrainReused, unsigned(reuse));
    const auto first = plan.first + Publish_Pan_Commands(plan, published);
    const ECS::PublicationView view{FrameBounds(sourceRect), destRect.X, destRect.Y};
    ECS::PublicationOrder order{localLights.count != 0 && DepthBuffer};
    PublicationRings rings(mapping);
    PublicationVoxels voxels(published);
    const bool replayedSun = pendingSun.Active(source);

    // World light commands belong before the first marker or HUD draw.
    // With no foreground, finish after the final world draw and its wake.
    const auto closeWorld = [&] {
        if (order.lightsPending && published.terrain) {
            Publish_Lights(localLights, destRect.X - sourceRect.X, destRect.Y - sourceRect.Y,
                DepthBuffer->Get_Scroll() + rings.zBounds.Y, published.World_Rect(), published.Kept_Color(),
                [&](const SpriteRasterCommand& cmd) { published.commands.push_back(cmd); });
        }
        order.CloseWorld(unsigned(published.commands.size()));
    };
    for (const auto& pending : std::span(batch.pending).subspan(first)) {
        const Rect bounds = Bounds_On(pending, source);
        ECS::ShapeRect placed;
        if (!view.Place(FrameBounds(bounds), placed)) continue;
        if (order.StartsForeground(pending.afterWorld, pending.command.mode)) closeWorld();

        auto command = pending.command;
        command.x = placed.x;
        command.y = placed.y;
        if (replayedSun && command.Light_Only() && Is_Terrain(command.mode) &&
            (prepareWorldPasses || command.Water_Material()))
            pendingSun.Publish_Receiver(command, bounds, published);
        const auto begin = published.commands.size();
        if (pending.voxel)
            voxels.Bind(command, bounds, pending.voxel, order.lightsPending, rings.zBounds.Y, published);
        published.commands.push_back(command);
        if (command.Has_Wake() && published.water.enabled) {
            published.commands.push_back(command.Wake_Area(destRect.X, destRect.Y,
                destRect.X + destRect.Width, destRect.Y + destRect.Height));
        }
        if (pending.actorPass != ECS::ActorPass::None) {
            published.actors.Append(pending.actorPass, begin, published.commands.size(), published.projections.size());
            if (pending.selection.motion && ECS::RenderMotion::active) {
                const auto mode = command.mode;
                const bool flat = mode == SceneRasterMode::Solid || mode == SceneRasterMode::GlyphMask ||
                    mode == SceneRasterMode::GlyphAlpha || mode == SceneRasterMode::ExtensionArgb ||
                    mode == SceneRasterMode::ParametricLine || mode == SceneRasterMode::MaskedLine;
                const bool shape = mode == SceneRasterMode::IndexedSprite || mode == SceneRasterMode::Voxel ||
                    mode == SceneRasterMode::LitSprite || mode == SceneRasterMode::ShadowSprite || Is_Blend(mode);
                const bool positioned = pending.selection.phase != 255 && !command.Light_Only() &&
                    !command.Ordered_RLE() && !command.Has_Wake() && !command.lightStride &&
                    (pending.voxel || !command.voxelY);
                ECS::RenderMotion::active->Emit(batch.motionTicket, pending.selection.motion, pending.actorPass,
                    begin, published.commands.size(), command, (flat || shape) && positioned,
                    shape && !Is_Hud_Art(command), pending.selection.phase);
            }
        }
        if (Is_Terrain(command.mode)) {
            // Terrain capture verifies that its Z/A pointers map to the planes copied above.
            ++published.terrain;
            continue;
        }
        if (source == pending.target.surface) {
            ++published.foreground;
            if (command.mode == SceneRasterMode::LitSprite) ++published.foregroundLit;
        }
        // Queued effect lines require a verified direct mapping for all accessed planes.
        if (Is_Depth_Line(command.mode)) continue;
        if (Is_Transition(command.mode)) {
            if (command.mode == SceneRasterMode::Chrono) published.chrono = batch.chrono;
            continue;
        }
        // Scene effects read the mapped depth without owning or modifying alpha.
        if (Is_Scene_Effect(command.mode)) continue;
        // Masked lines use the mapped scene alpha directly and never own a Z span.
        if (Is_Color_Mask(command.mode) || Is_Integer_Primitive(command.mode) ||
            (!pending.target.depth && Is_Hud_Art(command))) continue;
        rings.Capture(command, pending.target, published);
    }
    closeWorld();
    published.render.worldEnd = order.worldEnd;
    published.actors.Bind(batch.actorSources, published.publication.Version());
}

void Publish_Render_Passes(PublishedScene& scene, YR_RenderDeviceInfoV1 device)
{
    if (!prepareWorldPasses || !scene.terrain || scene.chrono ||
        scene.outsideMapping || !scene.mapped.Is_Valid()) return;
    const auto view = CaptureWorldView(scene);
    if (!view.HasWorld()) return;
    scene.render.frame = view.ExtensionFrame(device);
    prepareWorldPasses(scene.render);
}

void Append_Published_Sidebar(PublishedScene& scene)
{
    auto* high = (scene.indexed.Revision() || requestRgb888 || PaletteBank888::Active())
        ? &scene.indexed : nullptr;
    if (high && scene.tables.empty()) high->BindBase(scene.tables);
    sidebarCopy.Publish(scene.commands, scene.rows, scene.bytes, scene.tables, high);
    scene.layers.Bind(scene.commands.size() > scene.hudStart ? sidebarCopy.Radar() : nullptr);
}

// The old placement was removed by the opaque blit. No new tactical copy
// is needed when the retained foreground ends before this disjoint patch.
bool Refresh_Published_Sidebar()
{
    if (!sidebarCopy.pending || !VisibleSurface || published.surface != VisibleSurface ||
        !published.hudStart || !published.publication.Current() || published.publication.Detached() ||
        Sprite_Raster_In_Flight() || published.chrono || published.incomplete.Is_Valid() ||
        pauseBase.remaining.Is_Valid() || !published.layers.EndsAt(published, published.hudStart))
        return false;
    Retire_Sidebar_Endpoints();
    if (!sidebarCopy.Can_Publish(VisibleSurface, published.worldCopy) ||
        (published.bar && published.bar->art.bounds.Is_Overlapping(sidebarCopy.Bounds()))) return false;

    const auto cut = published.layers.Capture(published, published.hudStart).foreground;
    published.uploaded = false;
    try {
        Append_Published_Sidebar(published);
        YR_VXL_ADD(sidebar_refresh, 1);
        Trace_Gpu_Path("sidebar_version", "refresh", published.commands.size() - cut.commands);
        return true;
    } catch (const std::bad_alloc&) {
        // All offsets into the foreground remain valid. The pending pass is
        // still available for the existing ordered CPU fallback.
        cut.Trim(published);
        published.layers.Invalidate();
        return false;
    }
}

void Publish_Overlays(const Rect& destRect, bool sidebar, PublishedScene& published)
{
    if (published.commands.empty() && published.bar) published.Dispatch_Base(destRect.X, destRect.Y);
    published.Close_Foreground();
    if (sidebar) Append_Published_Sidebar(published);
}

// The live destination is protected by the caller's mouse mutex. Frozen
// cuts use the same stages on a private snapshot before exposing it.
void Publish(Surface* dest, const Rect& destRect, const Surface* source, const Rect& sourceRect, bool trackedColor,
    PublishedScene& published)
{
    const auto plan = Begin_Publication(dest, destRect, source, sourceRect, published);
    if (!plan) return;
    // Pin the device generation with the same camera used for the native
    // commands. A device switch during preparation cannot retag old work.
    const bool extension = dest == VisibleSurface && prepareWorldPasses;
    const auto device = extension ? RenderDevicePublication::Read() : YR_RenderDeviceInfoV1{};
    published.water = Capture_World_Camera(sourceRect, destRect, prepareWorldPasses != nullptr);
    const auto previous = published.prefix;
    const auto reused = published.commands.size();
    const auto mapping = Publish_Planes(dest, destRect, sourceRect, trackedColor, plan->retained, published);
    Publish_Commands(source, sourceRect, destRect, *plan, mapping, published);
#if defined(YR_DX11_PUBLICATION_CHECK)
    if (failPublication) throw std::bad_alloc();
#endif
    if (published.terrain) {
        const auto world = published.World_Rect();
        const auto kept = published.Kept_Color();
        waterImpacts.Publish(published.water, [&](int x, int y, int radius, unsigned phase) {
            // WaterImpacts already projects through the translated camera.
            auto cmd = SpriteRasterCommand::Impact_Area(x, y, radius, phase,
                world.left, world.top, world.right, world.bottom);
            if (cmd.width <= 0 || cmd.height <= 0) return;
            if (unsigned(cmd.y) < kept.bottom && unsigned(cmd.y + cmd.height) > kept.top &&
                unsigned(cmd.x) < kept.right && unsigned(cmd.x + cmd.width) > kept.left) return;
            published.commands.push_back(cmd);
        });
    }
    Publish_Overlays(destRect, plan->sidebar, published);
    if (batch.motionTicket && ECS::RenderMotion::active)
        ECS::RenderMotion::active->Publish(batch.motionTicket, published.MotionSource(),
            dest == VisibleSurface && !batch.actorSources.mixed && !published.actors.Empty() &&
            published.actors.CanDetach(ECS::WorldLifetime(), published.publication.Version(), published.terrain,
                published.render.worldEnd, published.hudStart, published.voxels.size(), published.projections.size()));
    // The forwarding pass already proved one output command per leading
    // tile. No pixel, command or pointer comparison on the render thread.
    // A device may have missed several publications, so keep the same id
    // only if ALL earlier retained slots survived at their original indices.
    auto& stream = published.prefix;
    if (plan->leading && stream.id) {
        assert(reused <= plan->leading && plan->leading <= published.hudStart);
        stream.commands = unsigned(plan->leading);
        if (previous.id == stream.id && previous.commandId && reused >= previous.commands) {
            stream.commandId = previous.commandId;
        } else {
            // As with TerrainHistory::New_Stream, only the game thread publishes.
            static std::uint64_t next = 0;
            if (++next == 0) ++next;
            stream.commandId = next;
        }
    }
    if (dest == VisibleSurface) {
        batch.terrain.publishedPrefix = plan->leading;
        if (extension && (mapping.mask || mapping.alpha)) Publish_Render_Passes(published, device);
    }
}

} // namespace

static bool Can_Queue_Primitive(const Surface* dest);
#include "game/gpu_chrono.inc"

bool Shroud_Frame_Ready() noexcept
{
    static const bool enabled = Enabled("YR_X64_GPU_SHROUD");
    return enabled && batch.frameActive && Sprites_Enabled() && Terrain_Enabled();
}

void Begin_Sidebar_Pips(Surface& target)
{
    if (!sidebarPips || sidebarPips->target != &target || !sidebarPips->shapes) return;
    const auto& controls = *sidebarPips->shapes;
    if (controls.meter.Is_Valid() && !Resolve_Panels(controls.meter)) return;
    if (sidebarPips && controls.buttons.Is_Valid() && !Resolve_Panels(controls.buttons)) return;
    if (!sidebarPips) return;
    if (!sidebarPips->panels && !sidebarPips->header && !sidebarPips->animation &&
        !sidebarPips->Radar_Bounds().Is_Valid()) {
        Materialize_Sidebar_Source();
        return;
    }
    // The view is disjoint from every SHP. A meter or button refresh must
    // not bake that independently retained outline into the software base.
    SidebarHudPass previous;
    previous.bounds = sidebarPips->shapes->bounds;
    previous.shapes = std::move(sidebarPips->shapes);
    if (Replay_Sidebar_Hud(previous, target, Point2D(0, 0))) sidebarPips->Update_Bounds();
    else sidebarPips->shapes = std::move(previous.shapes);
}

bool Can_Queue_Sidebar(Surface& target)
{
    // A scaled sidebar or a smaller cameo grid is composited from its finished
    // surface, so its HUD draws there in software instead of the deferred scene.
    return batch.frameActive && Sprites_Enabled() && &target == SidebarSurface &&
        DepthBuffer && AlphaBuffer && !target.Is_Direct_Draw() && !target.Is_Locked() &&
        YR::Display::Sidebar_Scale_Native() && YR::Display::Sidebar_Columns_Native() &&
        YR::Display::Sidebar_Cameo_Hud_Fits() && !Floating_Radar();
}

#include "game/gpu_panel_draw.inl"

static bool Can_Retain_Sidebar_Buttons(Surface& target)
{
    if (drawingRadarHeader || !sidebarPips || sidebarPips->target != &target ||
        sidebarPips->shapes.use_count() != 1 || !sidebarPips->shapes->Separate_Buttons() ||
        !Can_Queue_Sidebar(target) || typeid(target) != typeid(DSurface) ||
        pixelBorrows.Exposed(&target) || !target.Can_Lock()) return false;
    const auto& pair = sidebarPips->shapes->buttonArt->commands;
    // Repainting either button must be idempotent even if the other draw is cancelled.
    return pair.size() == 2 && !Bounds(pair[0]).Is_Overlapping(Bounds(pair[1]));
}

bool Try_Retain_Sidebar_Button(Surface& target, const ConvertClass& convert, const ShapeSet* shape,
    int frame, Point2D point, const Rect& window, unsigned slot)
{
    // A peer may have read, written or replaced the source. Inspect only the
    // snapshot that remains after its callback, never an earlier pointer.
    if (slot >= 2 || !Can_Retain_Sidebar_Buttons(target)) return false;
    const auto draw = Describe_Hud_Shape(target, convert, shape, frame, point, window, SHAPE_NORMAL);
    if (!draw || draw->mode != SceneRasterMode::IndexedSprite || draw->sourceStride != draw->dest.Width ||
        (draw->dest.Width & 3)) return false;
    const auto& art = *sidebarPips->shapes->buttonArt;
    const auto& old = art.commands[slot];
    if (old.mode != draw->mode || Bounds(old) != draw->dest) return false;
    // Raw, word-aligned rows have no packet padding. Compare one bounded
    // span (stock art is 64 x 31), including transparent holes, and the
    // actual palette. Neither a shape address nor a frame number proves identity.
    const auto size = std::size_t(old.width) * old.height;
    const auto* prior = reinterpret_cast<const unsigned char*>(art.bytes.data()) + art.rows[old.firstRow].rleOffset;
    return size <= 2048 && !std::memcmp(prior, draw->pixels, size) &&
        std::equal(draw->palette, draw->palette + 256, art.tables.data() + old.paletteOffset) &&
        art.palette888.Matches_Row(old.paletteOffset,draw->palette);
}

bool Begin_Sidebar_Commands(Surface& target, bool retainPair)
{
    if (drawingRadarHeader) return false;
    if (retainPair && Can_Retain_Sidebar_Buttons(target)) return true;
    // A meter replacement can still own the prior buttons. Only detach
    // their suffix from the new source, never from a shared visible copy.
    if (sidebarPips && sidebarPips->target == &target && sidebarPips->shapes.use_count() == 1 &&
        sidebarPips->shapes->Separate_Buttons() && !pixelBorrows.Exposed(&target)) {
        if (!Resolve_Panels(sidebarPips->shapes->buttons) || !sidebarPips) return false;
        auto& controls = *sidebarPips->shapes;
        SidebarHudPass prior;
        prior.shapes = controls.buttonArt;
        prior.bounds = controls.buttons;
        if (Replay_Sidebar_Hud(prior, target, {0, 0})) {
            controls.buttonArt.reset();
            controls.buttons = {0, 0, 0, 0};
            controls.hasButtons = false;
            controls.bounds = controls.meter;
            sidebarPips->Update_Bounds();
            return false;
        }
    }
    // A fresh forced pair can share the current meter. Finish any previous
    // pair first, including when its visible copy has already been consumed.
    if (sidebarPips && sidebarPips->target == &target && sidebarPips->shapes &&
        (sidebarPips->shapes->hasButtons || sidebarPips->shapes.use_count() != 1))
        Begin_Sidebar_Pips(target);
    return false;
}

// These HUD entry points run before Draw_Shape, which would normally
// resolve the lazy MIX reference. Load it at the same first draw, then
// let the existing packet own the clipped rows and palette through replay.
static const ShapeSet* Sidebar_Art(const ShapeSet* shape)
{
    const auto* data = reinterpret_cast<const SHPStruct*>(shape);
    if (!data || data->Flags != -1) return shape;
    auto& ref = const_cast<SHPReference&>(static_cast<const SHPReference&>(*data));
    if (!ref.Loaded) ref.Load();
    return reinterpret_cast<const ShapeSet*>(ref.Data);
}

SidebarInputScope::SidebarInputScope(bool eligible)
{
    Sync_Producer_World();
    // Start with an empty source. Never capture ordinary input over a
    // retained HUD, or capture buttons on a software-only display.
    if (!eligible || sidebarHudUsed || sidebarInput || batch.frameActive || sidebarPips ||
        !Sprites_Enabled() || !YR::Display::Sidebar_Scale_Native() ||
        !YR::Display::Sidebar_Columns_Native() || !YR::Display::Sidebar_Cameo_Hud_Fits() ||
        Floating_Radar()) return;
    // The transport here is CPU-only. It never asks the renderer to
    // cancel, expose its context or return the previous world publication.
    sidebarCapture = ProducerCapture::Read(true);
    if (!sidebarCapture.device) return;
    sidebarInput = this;
}

SidebarInputScope::~SidebarInputScope()
{
    if (sidebarInput != this) return;
    sidebarInput = nullptr;
    // No frame, failed copy or skipped sidebar. Keep input's CPU result.
    Materialize_Sidebar_Source();
}

bool Try_Queue_Input_Button(Surface& target, ConvertClass& convert, const ShapeSet* shape, int frame,
    const Point2D& point, const Rect& window)
{
    if (!sidebarInput || batch.frameActive || &target != SidebarSurface || !DepthBuffer || !AlphaBuffer ||
        !YR::Display::Sidebar_Scale_Native() || !YR::Display::Sidebar_Columns_Native() ||
        !YR::Display::Sidebar_Cameo_Hud_Fits() ||
        Floating_Radar() ||
        typeid(target) != typeid(DSurface) || target.Is_Direct_Draw() || target.Is_Locked() ||
        !target.Can_Lock() || pixelBorrows.Exposed(&target)) return false;
    const auto draw = Describe_Hud_Shape(target, convert, Sidebar_Art(shape), frame, point, window, SHAPE_NORMAL);
    // A lazy SHP load may have re-entered the engine or changed the device.
    if (!draw || !sidebarInput || !sidebarCapture.Current(true)) return false;
    // These are underlays, even for transparent skins. Group adjacent
    // buttons on one line without coupling the header to the bottom row.
    SidebarPanelScope panel(SidebarPanelScope::InputButtons);
    if (sidebarPips && sidebarPips->panels && !sidebarPips->panels->runs.empty()) {
        const auto& last = sidebarPips->panels->runs.back();
        if (last && last->part == panel.part) {
            const auto& a = last->bounds;
            const auto& b = draw->dest;
            panel.started = a.Y == b.Y && a.Height == b.Height &&
                (a.X + a.Width == b.X || b.X + b.Width == a.X);
        }
    }
    return Queue_Panel_Draw(target, *draw);
}

static bool Queue_Sidebar_Shape(Surface& target, const ConvertClass& convert, const ShapeSet* shape,
    int frame, Point2D point, const Rect& window, bool button)
{
    if (!Can_Queue_Sidebar(target)) return false;
    const auto draw = Describe_Hud_Shape(target, convert, Sidebar_Art(shape), frame, point, window,
        button ? SHAPE_NORMAL : SHAPE_WIN_REL);
    if (!draw) return false;
    if (!sidebarPips) sidebarPips.emplace().target = &target;
    if (sidebarPips->target != &target) return false;
    if (button && drawingRadarHeader) {
        return sidebarPips->header && Contains(sidebarPips->header->bounds, draw->dest) &&
            sidebarPips->header->Append_Shape(*draw);
    }
    if (draw->dest.Is_Overlapping(sidebarPips->Radar_Bounds()) || sidebarPips->Hits_Radar_Art(draw->dest)) return false;
    if (!sidebarPips->Append(*draw, button)) {
        if (!sidebarPips->bounds.Is_Valid()) sidebarPips.reset();
        return false;
    }
    if (button) sidebarPips->shapes->hasButtons = true;
    auto& region = button ? sidebarPips->shapes->buttons : sidebarPips->shapes->meter;
    region = Hud_Union(region, draw->dest);
    sidebarHudUsed = true;
    return true;
}

bool Try_Queue_Sidebar_Pip(Surface& target, const ConvertClass& convert, const ShapeSet* shape,
    int frame, Point2D point, const Rect& window)
{
    return Queue_Sidebar_Shape(target, convert, shape, frame, point, window, false);
}

bool Try_Replace_Sidebar_Pips(Surface& target, const ConvertClass& convert, const ShapeSet* shape,
    Point2D point, int step, const Rect& window, std::span<const SidebarPipRun> runs)
{
    if (!sidebarPips || sidebarPips->target != &target || !sidebarPips->shapes ||
        (sidebarPips->shapes->hasButtons && !sidebarPips->shapes->Separate_Buttons()) ||
        !sidebarPips->shapes->meter.Is_Valid() ||
        !Can_Queue_Sidebar(target) || pixelBorrows.Exposed(&target) || typeid(target) != typeid(DSurface) ||
        !target.Can_Lock() || window != target.Get_Rect()) return false;

    // Never detach the old source or its panels until every pip is captured.
    // A prior visible copy can continue owning the old immutable snapshot.
    const auto* art = reinterpret_cast<const SHPStruct*>(shape);
    if (!art || (art->Flags == -1 && !static_cast<const SHPReference&>(*art).Loaded)) return false;
    auto& current = sidebarPips->shapes;
    std::shared_ptr<SidebarHudShapes> next;
    try {
        next = std::make_shared<SidebarHudShapes>();
    } catch (const std::bad_alloc&) {
        return false;
    }
    for (const auto& run : runs) {
        for (int i = 0; i < run.count; ++i, point.Y += step) {
            const auto draw = Describe_Hud_Shape(target, convert, shape, run.frame, point, window, SHAPE_WIN_REL);
            if (!draw || draw->dest.Is_Overlapping(sidebarPips->Radar_Bounds()) ||
                sidebarPips->Hits_Radar_Art(draw->dest) || !next->Append(*draw, current.get())) return false;
        }
    }
    if (next->commands.size() != current->commands.size()) return false;
    next->meter = next->bounds;
    next->hasButtons = current->hasButtons;
    next->buttons = current->buttons;
    next->buttonArt = current->buttonArt;
    next->bounds = current->bounds;
    current = std::move(next);
    return true;
}

bool Try_Queue_Sidebar_Button(Surface& target, const ConvertClass& convert, const ShapeSet* shape,
    int frame, Point2D point, const Rect& window)
{
    return Queue_Sidebar_Shape(target, convert, shape, frame, point, window, true);
}

#include "game/gpu_radar_overlays.inc"
#include "game/gpu_radar_panel.inc"

bool Radar_Enabled()
{
    return Sprites_Enabled() && DSurface::Get_Primary_Color_Mode() == COLORMODE_565;
}

bool Try_Queue_Radar_Map(Surface& target, const Surface& radar, const Rect& area,
    const Rect& dirty, const Rect& view, unsigned short color)
{
    const Rect frame(area.X - 1, area.Y - 1, area.Width + 2, area.Height + 2);
    if (!Can_Queue_Sidebar(target) || !Radar_Enabled() || !radarCapture.Matches(&radar) ||
        target.Bytes_Per_Pixel() != 2 || !Contains(target.Get_Rect(), frame) || !Contains(area, view) ||
        (sidebarPips && sidebarPips->target != &target)) return false;
    const auto map = radarCapture.Snapshot();
    if (!map.Valid(area.Width, area.Height) || radar.Get_Width() != area.Width ||
        radar.Get_Height() != area.Height || (dirty.Is_Valid() && !dirty.Is_Overlapping(area))) return false;
    if (!Resolve_Panels(frame)) return false;
    if (sidebarPips && ((sidebarPips->shapes && sidebarPips->shapes->Hits_Controls(frame)) ||
        (sidebarPips->map.Is_Valid() && sidebarPips->map != area))) {
        Materialize_Sidebar_Source();
        if (sidebarPips) return false;
    }
    if (!sidebarPips) sidebarPips.emplace().target = &target;
    auto& pass = *sidebarPips;
    pass.gradients.reset();
    pass.map = area;
    pass.overlays = RadarOverlayScope::Snapshot(radar);
    pass.radar = map;
    pass.view = view;
    pass.ink = color;
    pass.Update_Bounds();
    sidebarHudUsed = true;
    return true;
}

bool Try_Draw_Sidebar_Radar(Surface& target, const Surface& radar, const Rect& area,
    const Rect& dirty, const Rect& view, unsigned short color)
{
    if (!Can_Queue_Sidebar(target) || &target == &radar || target.Bytes_Per_Pixel() != 2 ||
        DSurface::Get_Primary_Color_Mode() != COLORMODE_565 || !Contains(area, view) ||
        radar.Get_Width() != area.Width || radar.Get_Height() != area.Height) return false;
    const Rect frame(area.X - 1, area.Y - 1, area.Width + 2, area.Height + 2);
    if (!Contains(target.Get_Rect(), frame)) return false;
    if (sidebarPips && sidebarPips->Hits_Radar_Art(frame)) {
        if (!Resolve_Sidebar_Area(frame)) return false;
        if (sidebarPips && sidebarPips->Hits_Radar_Art(frame)) return false;
    } else if (!Resolve_Panels(frame)) return false;

    // The base copy clips to the radar. Discard the old view only if the copy
    // erases it completely or the new outline repaints the same pixels.
    if (sidebarPips) {
        if (sidebarPips->target != &target) return false;
        const auto& old = sidebarPips->view;
        if (sidebarPips->map.Is_Valid() ||
            (sidebarPips->gradients && !Contains(dirty, sidebarPips->gradients->bounds + sidebarPips->radarOrigin)) ||
            (sidebarPips->shapes && sidebarPips->shapes->Hits_Controls(frame)) ||
            (old.Is_Valid() && old != view && (!Contains(area, old) || !Contains(dirty, old)))) {
            Materialize_Sidebar_Source();
            if (sidebarPips) return false;
        }
    }
    // Neither the opaque map update nor the surrounding frame needs the old
    // outline. Leave the last visible placement intact until its copy succeeds.
    // Temporarily detach a fully covered event layer for the opaque base blit.
    // A partial copy instead resolves only the source involved in that access.
    const bool transfer = radarSource.surface == &radar &&
        Contains(dirty, radarSource.lines->bounds + area.Top_Left());
    auto events = transfer ? std::exchange(radarSource, RadarGradientSource{}) : RadarGradientSource{};
    auto previous = std::exchange(sidebarPips, std::nullopt);
    if (dirty.Is_Valid() && !target.Blit_From(dirty, radar, dirty - area.Top_Left())) {
        if (transfer) radarSource = std::move(events);
        sidebarPips = std::move(previous);
        return false;
    }
    target.Draw_Rect(frame, color);
    auto& pass = sidebarPips.emplace();
    pass.target = &target;
    if (previous) {
        pass.shapes = std::move(previous->shapes);
        pass.panels = std::move(previous->panels);
        pass.header = std::move(previous->header);
        pass.animation = std::move(previous->animation);
    }
    pass.view = view;
    pass.ink = color;
    if (transfer) {
        radarSource = std::move(events);
        radarSource.sealed = true;
        pass.gradients = radarSource.lines;
        pass.radarOrigin = area.Top_Left();
    }
    pass.Update_Bounds();
    sidebarHudUsed = true;
    return true;
}

bool Blit_Sidebar_Hud(Surface& dest, const Rect& destRect, Surface& source, const Rect& sourceRect)
{
    if (batch.independent) return false; // The caller must join before borrowing either page.
    if (!batch.frameActive || !sidebarPips || sidebarPips->target != &source || &dest != VisibleSurface ||
        dest.Is_Direct_Draw() || destRect.Width != sourceRect.Width || destRect.Height != sourceRect.Height ||
        !Contains(dest.Get_Rect(), destRect) || !Contains(source.Get_Rect(), sourceRect) ||
        !sidebarCopy.Covers_Update(*sidebarPips, VisibleSurface, destRect, sourceRect) ||
        (!published.commands.empty() && (published.worldCopy.Is_Overlapping(destRect) ||
            (published.bar && published.bar->art.bounds.Is_Overlapping(destRect))))) {
        return dest.Blit_From(destRect, source, sourceRect, false, true);
    }

    copyingSidebarHud = true;
    const bool copied = dest.Blit_From(destRect, source, sourceRect, false, true);
    copyingSidebarHud = false;
    if (copied) {
        // The copy replaced the base under the old overlay. The next tactical
        // publish gets this new snapshot; software access meanwhile can replay it.
        Trim_Published_Hud();
        sidebarOrigin.store(&source, std::memory_order_relaxed);
        sidebarDestination.store(&dest, std::memory_order_relaxed);
        sidebarCopy = {sidebarPips, &dest, destRect.Top_Left() - sourceRect.Top_Left(), true, destRect};
        sidebarInput = nullptr;
    }
    return copied;
}

void Hide_Sidebar_Hud()
{
    sidebarInput = nullptr;
    if (!sidebarHudUsed || !SpriteFrameScope::BeforePrimary(true)) return;
    Materialize_Sidebar_Source();
    if (!VisibleSurface) return;
    const SpritePresentScope guard(VisibleSurface);
    if (!guard) return;
    Materialize_Sidebar_Copy();
    sidebarHudUsed = sidebarPips || sidebarCopy.pass;
}

#ifdef YR_SPRITE_OFFSCREEN_CHECK
OffscreenSpriteFrame::OffscreenSpriteFrame()
{
    assert(!batch.frameActive && batch.pending.empty());
    batch.frameActive = true;
}

OffscreenSpriteFrame::~OffscreenSpriteFrame()
{
    assert(batch.pending.empty() && !lockScope && !copyScope);
    batch.frameActive = false;
    Clear_Batch();
}

std::size_t OffscreenSpriteFrame::Pending_Count() const
{
    return batch.pending.size();
}

const SpriteRasterCommand& OffscreenSpriteFrame::Pending_Command(std::size_t index) const
{
    return batch.pending.at(index).command;
}

bool OffscreenSpriteFrame::Replay_Pending(std::size_t index) const
{
    ReplayRange range;
    range.Include(batch.pending.at(index));
    return Replay_Selected(range, "test");
}

SpriteRasterInput OffscreenSpriteFrame::Borrow_Scene(const void* pixels, std::size_t pitch) const
{
    assert(lockScope && lockScope->Covers(published.surface.load()));
    return {published.width, published.height, {}, {}, published.commands, published.rows,
        published.bytes, published.tables, published.projections,
        {pixels, pitch, published.depth, published.alpha}};
}
#endif

// Only the window thread can offer or consume the ticket. No worker sees
// this scope, the producer queue, the visibility rings or any native surface.
struct RecordingOwner {
    SpriteFrameScope* frame{};
    BattlePresentTicket previous{};
};
static thread_local RecordingOwner recordingOwner;

bool SpriteFrameScope::CanRecord() noexcept
{
    // A retained circular color view still borrows the published primary.
    // Consume it on the normal locked path. Never lend it to a new producer.
    // Only inspect the primary's identity until its mutex is acquired.
    return !batch.frameActive && !batch.base.deferred && !lockScope && !copyScope && Scene_Enabled() &&
        battleCapture.Visible(VisibleSurface) && CompositeSurface && VisibleSurface != CompositeSurface &&
        VisibleSurface != TileSurface && !CompositeSurface->Is_Locked();
}

bool SpriteFrameScope::Recording() const noexcept
{
    return recordingOwner.frame == this;
}

bool SpriteFrameScope::ContinueRecording() const
{
    if (!active || !batch.independent) return true;
    return Recording() && (Battle_Recording_Busy(recordingOwner.previous) || BeforePrimary());
}

bool SpriteFrameScope::BeforePrimary(bool sidebar)
{
    if (!batch.independent) return true;
    // Consume before DXGI can pump messages. Nested or revoked producers
    // cannot acquire the publication on behalf of this scope.
    if (!recordingOwner.frame) return false;
    const auto [frame, previous] = std::exchange(recordingOwner, {});
    const auto image = battleCapture.Read();
    const auto source = batch.capture;
    Finish_Battle_Recording(previous, batch.pending.size(), sidebar);
    const bool current = battleCapture.RecordingTarget(VisibleSurface) && image == battleCapture.Read();
    battleCapture.EndRecording();
    if (!current || Sprite_Raster_In_Flight() || !Scene_Enabled() || !source.Current() ||
        batch.capture != source || batch.world != source.world ||
        !Acquire_Mouse_Mutex(frame->mutex, 100) || VisibleSurface->Is_Locked()) {
        if (frame->mutex) ReleaseMutex(std::exchange(frame->mutex, nullptr));
        // Do not publish through a stale context or touch an unowned scene.
        // An interrupted draw must be rebuilt from its own camera and rings.
        batch.capture.device = 0;
        Map.IsForceCompleteRedraw = true;
        Map.Flag_To_Redraw(GS_REDRAW_ALL);
        return false;
    }
    batch.independent = false;
    return true;
}

SpriteFrameScope::SpriteFrameScope(bool eligible, bool mainWorld)
{
    if (batch.frameActive) return;
    Sync_Producer_World();
    const auto previous = Take_Battle_Recording(mainWorld && eligible);
    if (!Scene_Enabled()) {
        if (eligible) renderBudget.Path(false);
        return;
    }
    if (eligible && !previous) Cancel_Battle_Raster();
    const auto source = eligible ? ProducerCapture::Read(bool(previous)) : ProducerCapture{};
    if (eligible) renderBudget.Path(source.device != 0);
    if (sidebarInput && sidebarCapture != source) {
        sidebarInput = nullptr;
        Materialize_Sidebar_Source();
    }
    if (!source.device || (!previous && !Acquire_Mouse_Mutex(mutex, 100)) ||
        !source.Current(bool(previous)) || batch.world != source.world) {
        if (previous) Finish_Battle_Recording(previous, 0, false);
        if (mutex) ReleaseMutex(mutex);
        mutex = nullptr;
        Flush_Sprite_Batch();
        if (batch.pending.empty()) Clear_Batch();
        Hide_Sidebar_Hud();
        return;
    }
    if (previous) {
        recordingOwner = {this, previous};
        batch.independent = true;
    }
    // The tactical pan pass decides which background commands remain valid.
    if (!batch.terrain.tile) Clear_Batch(batch.base.expired);
    if (Gpu_Path_Output()) {
        static thread_local SurfaceWork counters;
        counters = {};
        surfaceWork = &counters;
    }
    pendingSun.Reset();
    batch.capture = source;
    collectingActorCommands = actorCommands && actorCommands->Begin(source);
    batch.frameActive = true;
    active = true;
}

SpriteFrameScope::~SpriteFrameScope()
{
    if (!active) return;
    terrainHandoff.Invalidate();
    if (radarSource.lines) radarSource.sealed = true;
    if (BeforePrimary()) {
        if (pauseBase.remaining.Is_Valid() && (published.surface != pauseBase.owner || published.commands.empty()))
            pauseBase.Resolve();
        if (sidebarCopy.pending && !(UseSealedFrame() && Refresh_Published_Sidebar()))
            Materialize_Sidebar_Copy();
    } else {
        Sync_Producer_World();
        Clear_Batch();
        batch.independent = false;
    }
    if (batch.bloomBackgroundLost) {
        Map.IsForceCompleteRedraw = true;
        Map.Flag_To_Redraw(GS_REDRAW_ALL);
    }
    if (collectingActorCommands) actorCommands->End();
    collectingActorCommands = false;
    batch.frameActive = false;
    batch.capture = {};
    if (mutex && !BattleMouseHandoff::Offer(mutex)) ReleaseMutex(mutex);
    if (surfaceWork) {
        surfaceWork->Report();
        surfaceWork = nullptr;
    }
}

SpriteLockScope::SpriteLockScope(const Surface* first, const Surface* second)
    : parent(lockScope), first(first), second(second)
{
    lockScope = this;
}

SpriteLockScope::~SpriteLockScope()
{
    assert(lockScope == this);
    lockScope = parent;
}

bool SpriteLockScope::Covers(const Surface* surface) const
{
    if (first == surface) return !retryFirst;
    if (second == surface) return !retrySecond;
    return parent && parent->Covers(surface);
}

SpriteAccessScope::SpriteAccessScope(Surface* dest, const Rect& destRect,
    const Surface* source, const Rect* sourceRect)
    : locks(dest, source)
{
    if (copyingSidebarHud && dest == VisibleSurface && source == SidebarSurface) return;
    if (copyScope && copyScope->tracksCopies &&
        dest == copyScope->dest && source == copyScope->source) {
        // Prep_For_Blit supplies the actual clipped restore, including a
        // full fallback. A clean retained background never takes this path.
        // Only a real blit reaches this fallback, including abandoned
        // deferred transfers. Both operands must have linear storage.
        if (batch.base.deferred && (batch.base.Tracks(dest) || batch.base.Tracks(source)))
            batch.base.deferred.Restore();
        if (dest == VisibleSurface || source == VisibleSurface) {
            pauseBase.Resolve();
            published.Restore_Color();
        }
        tileClear.Damage(dest, destRect);
        compositeClear.Damage(dest, destRect);
        batch.sidebar.Damage(dest, destRect);
        batch.visible.Damage(dest, destRect);
        return;
    }
    Damage_Terrain_Base(dest, destRect);
    // If a bounded borrow failed, the actual DSurface lock must retry
    // under the mutex instead of relying on a successful access scope.
    if (source && !Materialize(source, sourceRect, "SpriteAccessScope.source")) locks.Require_Access(source);
    if (!Materialize(dest, &destRect, !source ? "SpriteAccessScope.draw" :
        source == SidebarSurface ? "SpriteAccessScope.sidebar" :
        source == CompositeSurface ? "SpriteAccessScope.composite" : "SpriteAccessScope.blit")) locks.Require_Access(dest);
}

TerrainAccessScope::TerrainAccessScope(Surface* dest, const TerrainDiamond& diamond)
    : locks(dest)
{
    const auto& r = diamond.bounds;
    Damage_Terrain_Base(dest, {r.x, r.y, r.width, r.height});
    const Coverage<TerrainDiamondRow> coverage{diamond.bounds, diamond.rows.data()};
    if (!Materialize(dest, &coverage, "TerrainAccessScope")) locks.Require_Access(dest);
}

bool Clip_Pan_Row(SpriteRasterRow& row, SceneRasterMode mode, unsigned left, unsigned width)
{
    if (Is_Terrain(mode)) {
        const unsigned start = (std::max)(left, row.firstColumn);
        const unsigned end = (std::min)(left + width, row.firstColumn + row.pixelCount);
        if (start < end) {
            const unsigned skip = start - row.firstColumn;
            row.rleOffset += skip;
            if (row.baseZ < 0) row.Bind_Water(row.Water_Bit() + skip);
            if (Has_Terrain_Depth(mode)) row.depthOffset += skip;
        }
        row.firstColumn = start < end ? start - left : 0;
        row.rleSize = row.pixelCount = start < end ? end - start : 0;
    } else if (mode == SceneRasterMode::IndexedSprite || row.pixelCount) {
        row.rleOffset += left;
        if (row.depthOffset != SpriteRasterRow::FlatDepth) row.depthOffset += left;
        row.rleSize = width;
        if (row.pixelCount) row.pixelCount = width;
    } else if (left && row.depthOffset != SpriteRasterRow::FlatDepth) {
        // The SHP skip has already established where Z starts, possibly
        // after a transparent run. Clip in that coordinate system without
        // walking the tokens on the CPU or changing the original row.
        if (Is_Warp(mode) || std::uint64_t(row.firstColumn) + left + width > 65535u) return false;
        row.firstColumn += left;
    } else if (left) {
        if (left > unsigned((std::numeric_limits<int>::max)() - row.leadSkip)) return false;
        row.leadSkip += int(left);
    }
    return true;
}

void SpriteDetail::TerrainPanRows::Stage(unsigned slot, const SpriteRasterCommand& draw,
    const Rect& area, const Rect& kept, std::span<const SpriteRasterRow> source) noexcept
{
    const unsigned first = draw.firstRow + unsigned(kept.Y - area.Y);
    const unsigned left = unsigned(kept.X - area.X);
    for (unsigned y = 0; y < unsigned(kept.Height); ++y) {
        auto& out = spans[used + y];
        out = source[first + y];
        if (!Clip_Pan_Row(out, draw.mode, left, unsigned(kept.Width))) return;
    }
    cuts[count++] = {slot, draw.firstRow, used, unsigned(kept.Height), area, draw.mode};
    used += unsigned(kept.Height);
}

static bool Keep_Ordered_Edges(PendingDraw& pending, const Rect& kept)
{
    auto& cmd = pending.command;
    // SpriteAccessScope resolved all prior writers of the shared byte
    // ranges (including their Z tests) before capture. Only stores inside
    // those same ranges can feed this walk. Other overlapping pixels use
    // the scene in draw order if kept, and have no consumers if discarded.
    // TerrainHistory::Mapped excludes Warp and noncanonical ring mappings,
    // and later shared reads must themselves resolve any overlapping draw.
    const bool lit = cmd.mode != SceneRasterMode::ShadowSprite && !cmd.Unlit();
    if (!pending.target.depth || Is_Hud_Art(cmd) || (lit && Shroud_Deferred())) return false;
    OrderedRleCrop old{cmd.voxelX, unsigned(cmd.width)};
    if (cmd.Cropped_RLE()) std::memcpy(&old, batch.bytes.data() + cmd.Crop_Word(), sizeof(old));
    const OrderedRleCrop crop{old.pitch, old.width, old.left + kept.X - cmd.x, old.top + kept.Y - cmd.y};
    auto next = cmd;
    next.width = kept.Width;
    next.height = kept.Height;
    const unsigned count = crop.Hidden(next);
    const auto first = batch.bytes.size();
    const auto end = first + 4 + count * 2;
    if (end > OrderedRleCrop::StreamWords) return false;
    BatchAppend append;
    try {
        batch.bytes.resize(end);
    } catch (const std::bad_alloc&) {
        return false;
    }
    auto* out = batch.bytes.data() + first;
    std::memcpy(out, &crop, sizeof(crop));
    out += 4;
    // Only a newly cut edge needs a snapshot. A retained prefix is
    // immutable, so carry old edge samples into the new compact record.
    // Do not visit the interior, copy the RLE stream or resolve the scene.
    if (old.top) {
        const auto words = 2 * old.width * old.top;
        std::memcpy(out, batch.bytes.data() + cmd.Crop_Word() + 4, words * sizeof(unsigned));
        out += words;
    }
    const auto bottom = crop.top + (crop.width == unsigned(kept.Width) ? 0 : kept.Height);
    for (unsigned y = old.top; y < bottom; ++y) {
        const int dy = int(y - old.top);
        const auto* colorRow = pending.target.pixels + dy * (pending.target.pitch / 2);
        auto* depthRow = Depth_Row(pending.target.depth, pending.target.depthStride, dy);
        auto* alphaRow = lit ? Alpha_Row(pending.target.alpha, pending.target.alphaStride, dy) : nullptr;
        for (unsigned x = 0; x < crop.width;) {
            if (y >= crop.top && x == crop.left) {
                x += kept.Width;
                continue;
            }
            if (!old.Visible(x, y, cmd.width)) {
                const auto at = cmd.Crop_Word() + 4 + 2 * old.Slot(x, y, cmd.width);
                *out++ = batch.bytes[at];
                *out++ = batch.bytes[at + 1];
            } else {
                const auto dx = x - old.left;
                const auto depth = *Blit_Wrap_Z_Buffer(depthRow + dx);
                const auto alpha = lit ? *Blit_Wrap_A_Buffer(alphaRow + dx) : 0;
                if (alpha >= 256) return false;
                *out++ = (unsigned(depth) << 16) | colorRow[dx];
                *out++ = alpha;
            }
            ++x;
        }
    }
    cmd.Bind_Crop(unsigned(first));
    append.committed = true;
    return true;
}

// A pan discards the uncovered part of the old tile surface. Clip only
// retained commands here. Ordinary copies must still preserve both sides.
static bool Clip_Pan_Command(PendingDraw& pending, const Rect& source,
    std::span<const SpriteRasterRow> prepared)
{
    auto& draw = pending.command;
    if (pending.target.surface != TileSurface || batch.Mirror(pending).surface || pending.voxel || !pending.target.pixels ||
        !pending.target.alpha || (!Is_Terrain(draw.mode) && draw.mode != SceneRasterMode::LitSprite &&
        draw.mode != SceneRasterMode::IndexedSprite && draw.mode != SceneRasterMode::ShadowSprite &&
        !Is_Blend(draw.mode))) return false;
    const Rect kept = Intersect(Bounds(draw), source);
    if (!kept.Is_Valid()) return false;
    // A bottom cut just stops the walk. For other cuts preserve the
    // earlier stores which can supply later token or depth samples.
    if (draw.Ordered_RLE() && (kept.Y != draw.y || kept.X != draw.x ||
        (kept.Width != draw.width && (kept.Height > 1 || draw.Cropped_RLE()))) &&
        !Keep_Ordered_Edges(pending, kept)) return false;
    const unsigned left = kept.X - draw.x;
    const unsigned top = kept.Y - draw.y;
    unsigned first = draw.firstRow + (draw.Ordered_RLE() ? 0 : top);
    if (kept.Width != draw.width && !draw.Ordered_RLE()) {
        // Keep the immutable source. Even a precomputed cut must fit the
        // live budget, including rows appended since the old frame returned.
        if (batch.rows.size() + kept.Height > TerrainHistory::MaxRows) return false;
        BatchAppend append;
        try {
            if (prepared.size() == unsigned(kept.Height) && Is_Terrain(draw.mode)) {
                batch.rows.insert(batch.rows.end(), prepared.begin(), prepared.end());
                terrainPanTotals.usedRows += prepared.size();
            } else {
                for (int y = 0; y < kept.Height; ++y) {
                    auto row = batch.rows[first + y];
                    if (!Clip_Pan_Row(row, draw.mode, left, unsigned(kept.Width))) return false;
                    batch.rows.push_back(row);
                }
            }
        } catch (const std::bad_alloc&) {
            return false;
        }
        first = append.firstRow;
        append.committed = true;
    }
    pending.target.pixels += top * (pending.target.pitch / 2) + left;
    if (pending.target.depth) pending.target.depth = Blit_Wrap_Z_Buffer(Depth_Row(pending.target.depth, pending.target.depthStride, top) + left);
    pending.target.alpha = Blit_Wrap_A_Buffer(Alpha_Row(pending.target.alpha, pending.target.alphaStride, top) + left);
    draw.x = kept.X;
    draw.Clip_Water_Profile(int(left), int(top));
    if (draw.lightStride) draw.lightOffset=draw.Light_Byte(left,top);
    draw.y = kept.Y;
    draw.width = kept.Width;
    draw.height = kept.Height;
    draw.firstRow = first;
    return true;
}

bool Clip_For_Pan(PendingDraw& pending, const Rect& source)
{
    return Clip_Pan_Command(pending, source, {});
}

// Only Begin_Terrain_Frame can arm this prefix, after checking the complete
// pair. Repeat the identity and plane checks at both ends of the native blit:
// a nested read, replacement or pan may intervene before Commit.
static std::size_t Reattachable_Tiles(const Surface* dest, const Rect& destRect,
    const Surface* source, const Rect& sourceRect) noexcept
{
    const auto& history = batch.terrain;
    if (!history.detachedTiles || batch.terrainDestination ||
        history.detachedTiles > batch.pending.size() || source != TileSurface || dest != CompositeSurface ||
        destRect != sourceRect || batch.pending.front().target.surface != source ||
        !history.Same_Mapping(dest, sourceRect)) return 0;
    return history.detachedTiles;
}

SpriteCopyScope::SpriteCopyScope(Surface* dest, const Rect& destRect,
    const Surface* source, const Rect& sourceRect)
    : SpriteCopyScope(dest, destRect, source, sourceRect, false)
{
}

SpriteCopyScope::SpriteCopyScope(Surface* dest, const Rect& destRect,
    const Surface* source, const Rect& sourceRect, bool pan)
    : locks(dest, source), dest(dest), source(source), destRect(destRect), sourceRect(sourceRect),
      tracksCopies(batch.frameActive && dest != source &&
          destRect.Width == sourceRect.Width && destRect.Height == sourceRect.Height &&
          Contains(dest->Get_Rect(), destRect) && Contains(source->Get_Rect(), sourceRect)),
      parent(copyScope)
{
    copyScope = this;
    // Only the explicit owner barrier may start a normal primary copy.
    // Urgent reads/writes use Materialize and its cancellation guard.
    if (batch.independent && (dest == VisibleSurface || source == VisibleSurface)) tracksCopies = false;
    // An entire replacement can discard the preceding GPU overlay on success.
    // A partial replacement must preserve its other pixels in the software surface.
    if (tracksCopies && dest == VisibleSurface) {
        // A partial replacement cannot publish over unresolved pixels. Let
        // the ordinary blit prepare both operands again and skip Commit.
        const auto retryBlit = [&] {
            tracksCopies = false;
            locks.Require_Access(dest);
            locks.Require_Access(source);
        };
        // A device/world change invalidates recording even when all raw
        // surface addresses happen to be reused. Fall through to a CPU copy.
        if (!batch.CanPublish() || published.publication.Detached() ||
            (published.incomplete.Is_Valid() && published.surface == dest &&
                !Contains(destRect, published.incomplete))) {
            Sync_Producer_World();
            retryBlit();
            return;
        }
        if (dest == sidebarCopy.target) sidebarCopy.Damage(destRect);
        if (dest == sidebarCopy.target && sidebarCopy.Bounds().Is_Overlapping(destRect)) {
            if (!Materialize(dest, &destRect, "SpriteCopyScope.hud_overlap")) {
                retryBlit();
                return;
            }
        }
        if (published.bar && destRect != published.bar->owner && !Contains(destRect, published.bar->art.bounds) &&
            !Materialize(dest, nullptr, "SpriteCopyScope.partial_world")) {
            retryBlit();
            return;
        }
        auto world = std::span(published.commands);
        if (sidebarCopy.target == dest && !sidebarCopy.pending)
            world = world.first((std::min)(published.hudStart, world.size()));
        // Publication clips all world commands to worldCopy. Only a smaller
        // replacement (or a separate HUD) needs individual containment checks.
        enum class Replacement { Complete, Partial };
        const auto replacement = world.size() <= published.hudStart && Contains(destRect, published.worldCopy)
            ? Replacement::Complete : Replacement::Partial;
        if (replacement == Replacement::Partial && !std::ranges::all_of(world, [&](const auto& command) {
                return Contains(destRect, Bounds(command));
            }) && (source != CompositeSurface || !Retain_Command_Bar(world, destRect))) {
            if (!Materialize(dest, nullptr, "SpriteCopyScope.partial_world")) {
                retryBlit();
                return;
            }
        }
        // Preflight can itself consume an older CPU replay. Remember the
        // publication remaining after it, before calling the native blit.
        destinationVersion = published.publication.Version();
    } else {
        const auto area = Rect_Coverage(destRect);
        if (!Materialize(dest, &area, "SpriteCopyScope.destination", tracksCopies)) {
            tracksCopies = false;
            locks.Require_Access(dest);
        }
    }
    if (!tracksCopies) {
        if (!Materialize(source, &sourceRect, "SpriteCopyScope.source")) locks.Require_Access(source);
        return;
    }
    if (!batch.MayTouch(source)) return;
    auto& history = batch.terrain;
    std::size_t planned = 0;
    if (pan) {
        ++terrainPanTotals.selections;
        // Native surface preparation may just have consumed part of the
        // prefix. Take only what is still certified and retire it before
        // the first row mutation. Direct copies never spend this plan.
        if (history.plannedTiles && batch.panEdges.source == sourceRect &&
            history.detachedTiles <= batch.pending.size() && history.detachedTiles &&
            batch.pending.front().target.surface == source)
            planned = (std::min)(history.plannedTiles, history.detachedTiles);
        history.Changed_From(0);
        const auto& input = batch.panCommands;
        if (planned && planned <= input.classified && input.destination == destRect &&
            input.Matches(history, batch.world, batch.capture))
            history.recordedTiles = planned;
    }
    // A packed one-to-one replacement contains every source command,
    // including a warp sampling across a row boundary and masked lines.
    if (sourceRect.X == 0 && sourceRect.Y == 0 && destRect.X == 0 && destRect.Y == 0 &&
        sourceRect.Width == source->Get_Width() && sourceRect.Height == source->Get_Height() &&
        sourceRect.Width == dest->Get_Width() && dest->Stride() == 2 * sourceRect.Width) return;
    FrameCost::Timer selection(FrameCost::ReplaySelect);
    ReplayRange selected;
    if (planned) {
        ++terrainPanTotals.reused;
        terrainPanTotals.usedTiles += planned;
        const auto sourceArea = Rect_Coverage(sourceRect);
        auto* cuts = batch.panRows.get();
        if (cuts && cuts->stream != history.id) cuts = nullptr;
        unsigned edge = 0;
        batch.panEdges.Visit_Edges(planned, [&](unsigned i) {
            auto& pending = batch.pending[i];
            const auto prepared = cuts ? cuts->Take(i, pending.command) : std::span<const SpriteRasterRow>{};
            const bool covered = Overlaps(Coverage_On(pending, source), sourceArea);
            const bool kept = covered && Clip_Pan_Command(pending, sourceRect, prepared);
            if (covered && !kept) selected.Include(pending);
            if (history.recordedTiles) batch.panCommands.Resolve(edge++, pending.command, kept);
        });
    }
    const auto skip = pan ? planned :
        history.tile && source == history.composite && dest == VisibleSurface &&
        Contains(sourceRect, history.view) ? history.forwarded : Reattachable_Tiles(dest, destRect, source, sourceRect);
    for (auto& pending : std::span(batch.pending).subspan(skip)) {
        const Rect area = Bounds_On(pending, source);
        if ((pending.command.mode == SceneRasterMode::RgbMultiplyingLine ||
             pending.command.mode == SceneRasterMode::DepthAntialiasLine) && area.Is_Overlapping(sourceRect) &&
            area.X - int(Line_Alpha_Back(pending.command, batch.rows[pending.command.firstRow])) < sourceRect.X) {
            // The copy would lose part of the line's original alpha footprint.
            pending.selection.selected = true;
        } else if ((pending.command.mode == SceneRasterMode::MaskedLine || Is_Depth_Line(pending.command.mode)) &&
            dest != VisibleSurface &&
            (destRect.X != sourceRect.X || destRect.Y != sourceRect.Y) && area.Is_Overlapping(sourceRect)) {
            // Only the final visible copy translates the scene planes with the color.
            pending.selection.selected = true;
        } else if (Is_Warp(pending.command.mode) && area.Is_Valid()) {
            if (Overlaps(Rect_Coverage(area), Rect_Coverage(sourceRect))
                && !Can_Copy_Warp(pending, *source, sourceRect, *dest, destRect)) pending.selection.selected = true;
        } else if (!Contains(sourceRect, area) && Overlaps(Coverage_On(pending, source), Rect_Coverage(sourceRect))) {
            pending.selection.selected = !pan || !Clip_For_Pan(pending, sourceRect);
        }
        if (pending.selection.selected) selected.Include(pending);
    }
    selection.Stop();
    const GpuReplayAccess access{"SpriteCopyScope.partial_copy", sourceRect.X, sourceRect.Y,
        sourceRect.Width, sourceRect.Height};
    if (selected.count && !Replay_Selected(selected, "partial_copy", &access)) {
        tracksCopies = false;
        locks.Require_Access(dest);
        locks.Require_Access(source);
    }
}

SpriteCopyScope::~SpriteCopyScope()
{
    assert(copyScope == this);
    copyScope = parent;
}

void Note_Terrain_Clear(const Surface& surface, unsigned short color) noexcept
{
    if (batch.frameActive) return;
    if (&surface == TileSurface) tileClear = {&surface, color};
    if (&surface == CompositeSurface) compositeClear = {&surface, color};
}

void Set_Scene_Pan(int dx, int dy) noexcept
{
    if (batch.frameActive) batch.pan = {dx, dy};
}

template<class More>
static void Prepare_Actor_Layouts(More more, bool paced) noexcept
{
    if (batch.frameActive || !more()) return;
    const auto source = ProducerCapture::Read(true);
    if (!source.device) return;
    if (!actorCommands) actorCommands.reset(new (std::nothrow) ActorCommands);
    if (actorCommands) actorCommands->Prepare(source, more, paced);
}

void Prepare_Actor_Commands(const BattlePresentTail& previous) noexcept
{
    Prepare_Actor_Layouts([&] { return previous.HasPreparationTime(); }, false);
}

void Prepare_Paced_Actor_Commands(const BattlePresentTail& current) noexcept
{
    // Only the owner's relative programs are independent of the next
    // input/camera. No terrain, active object, native surface or context.
    // CanContinue rejects already passed, completed and superseded work.
    if (ECS::SimulationConfigured())
        Prepare_Actor_Layouts([&] { return current.CanContinue(); }, true);
}

void Prepare_Terrain_Pan(const Rect& source, const Rect& destination, const BattlePresentTail& previous) noexcept
{
    // Only producer-owned TMP values are read. No access to the sealed
    // scene, native surfaces, ring addresses or the immediate context.
    if (!batch.frameActive)
        batch.Prepare_Pan(source, [&] { return previous.HasPreparationTime(); },
            &destination, ProducerCapture::Read(true));
}

bool Begin_Terrain_Frame(const Rect& view, bool full)
{
    if (!batch.frameActive) return full;
    full |= batch.bloomBackgroundLost;
    batch.bloomBackgroundLost = false;
    // A skipped visible copy leaves a pending translation, unlike a missed
    // GPU submit. Do not apply that mapping to another pair of surfaces.
    if (batch.visible.pan.X || batch.visible.pan.Y) {
        batch.base.deferred.Restore();
        batch.visible.source = nullptr;
    }
    auto& saved = batch.terrain;
    saved.recordedTiles = 0; // Unpublished output from a skipped visible copy.
    if (full || !saved.Matches(TileSurface, CompositeSurface, view) || saved.retainedCommands > batch.pending.size()) {
        // Discard the entire draw stream. Only the exact, undamaged pair
        // may survive until this redraw's one-to-one background blit.
        auto& base = batch.base;
        Clear_Batch((saved.tile || base.expired) && base.tile == TileSurface &&
            base.composite == CompositeSurface && base.copiedView == view);
        base.expired = false;
        base.redrawing = base.tile != nullptr;
        return true;
    }
    // The previous foreground was transient. Remove its suffix even if some
    // predecessors have already been consumed by a CPU surface read.
    batch.pending.resize(saved.retainedCommands);
    batch.actorSources = {}; // The retained prefix contains terrain only.
    saved.Changed_From(batch.pending.size());
    saved.detachedTiles = saved.forwarded;
    saved.forwarded = 0;
    batch.rows.resize(saved.rows);
    batch.bytes.resize(saved.bytes);
    batch.tables.resize(saved.tables);
    batch.indexed.Trim(batch.tables);
    batch.lookups.resize(saved.lookups);
    batch.Detach_Mirrors(saved.tile);
    saved.tile = nullptr; // A failed or skipped background copy cannot be reused.
    batch.reusingTerrain = true;
    return false;
}

void Discard_Battlefield_Frame() noexcept
{
    Sync_Producer_World();
    // Like a full terrain redraw, all pending world draws lose both of their
    // destinations. Do not replay them into planes which are about to retire.
    // Sidebar art and radar are independent of these planes.
    Clear_Batch();
    batch.bloomBackgroundLost = false;
}

void Invalidate_Terrain_Frame() noexcept
{
    terrainHandoff.Invalidate();
    Sync_Producer_World();
    batch.base.deferred.Restore();
    batch.visible.source = nullptr;
    // Full redraw clears Z and alpha after Begin_Terrain_Frame. Neither
    // clear writes RGB565. Outside that pass invalidate both as before.
    if (!batch.frameActive || !batch.base.redrawing) batch.base.tile = nullptr;
    batch.terrain.tile = nullptr;
    batch.terrain.detachedTiles = 0;
    batch.terrain.plannedTiles = batch.terrain.recordedTiles = 0;
}

bool SpriteCopyScope::Can_Reuse_Background(const Surface& dest, const Rect& area, const Surface& source)
{
    const auto& base = batch.base;
    if (!base.redrawing || base.tile != &source || base.composite != &dest || base.damage.right ||
        area != base.copiedView || !batch.frameActive || !copyScope || !copyScope->tracksCopies ||
        copyScope->dest != &dest || copyScope->source != &source ||
        copyScope->destRect != area || copyScope->sourceRect != area ||
        dest.Is_Locked() || source.Is_Locked() || typeid(source) != typeid(DSurface) ||
        typeid(dest) != typeid(DSurface) || !source.Can_Lock() || !dest.Can_Lock()) return false;

    // Only an unbounded Lock can leave a writable alias after Unlock.
    // Reuse its existing verification path, never scan an unexposed pair.
    return !base.Borrowed() || base.Matches_Pixels(area, area.Top_Left());
}

// This is an exact retained pair. No borrowed address may observe either
// deferred surface or the old primary while the replacement is being built.
static bool Defer_Color_Pan(const Rect& dst, Point2D shift, ColorRows dest)
{
    auto& base = batch.base;
    const auto& visible = batch.visible;
    const auto& view = base.copiedView;
    const auto offset = published.worldCopy.Top_Left() - visible.area.Top_Left();
    const auto mapped = view + offset;
    if (visible.source != base.tile || visible.moved != dst ||
        published.surface != VisibleSurface || !VisibleSurface || published.commands.empty() ||
        VisibleSurface->Is_Locked() || pixelBorrows.Exposed(VisibleSurface) ||
        published.prefix.id != batch.terrain.id || published.mapped != mapped ||
        !Contains(visible.area, view) || offset.X < 0 || offset.Y < 0 ||
        dst != Intersect(view, view + shift) || std::abs(shift.X) > ColorWindow::Margin ||
        std::abs(shift.Y) > ColorWindow::Margin || dst.Size() <= view.Size() / 2) return false;

    auto& window = published.window;
    auto& pending = base.deferred;
    if (pending) {
        if (pending.delta.X || pending.delta.Y || mapped != window.world) return false;
        std::swap(pending.tile, pending.composite);
    } else {
        // Never replace a still-published snapshot until its linear view
        // has been restored. No allocation on subsequent pans of this pair.
        if (window.active) return false;
        auto* other = static_cast<unsigned short*>(base.tile->Lock());
        if (!other) return false;
        base.tile->Unlock();
        if (!window.Seed(published.width, published.height, mapped, dest, view.Top_Left())) return false;
        const auto rows = window.Rows();
        pending.prior = {rows.At(offset), rows.pitch};
        pending.tile = dest;
        pending.composite = {other, base.tile->Stride() / 2};
        pending.view = view;
    }
    pending.delta = shift;
    pending.copied = false;
    return true;
}

bool Move_Terrain_Color(const Rect& destRect, const Rect& sourceRect)
{
    if (Pan_Terrain_Frame(destRect, sourceRect) ||
        CompositeSurface->Blit_From(destRect, *TileSurface, sourceRect)) return true;
    // Neither copy established the new mapping. No retained command may
    // survive the caller's full Z/alpha clear and terrain redraw.
    Discard_Battlefield_Frame();
    return false;
}

bool Pan_Terrain_Frame(const Rect& destRect, const Rect& sourceRect)
{
    if (!batch.frameActive || !batch.reusingTerrain ||
        !Contains(batch.terrain.view, destRect) || !Contains(batch.terrain.view, sourceRect)) return false;
    auto* dest = CompositeSurface;
    // Clip retained draws before moving the rings. Unsupported edges still
    // replay against their original rows. Completely hidden draws retire.
    SpriteCopyScope copy(dest, destRect, TileSurface, sourceRect, true);
    if (!copy.tracksCopies) return false;
    const bool borrowed = dest->Is_Locked();
    auto* pixels = static_cast<unsigned short*>(dest->Lock());
    if (!pixels) {
        Flush_Sprite_Batch();
        return false;
    }
    const int pitch = dest->Stride();
    const Point2D shift = destRect.Top_Left() - sourceRect.Top_Left();
    auto& base = batch.base;
    auto& visible = batch.visible;
    const bool pair = !borrowed && base.tile && base.tile == TileSurface && base.composite == dest &&
        base.copiedView == batch.terrain.view && destRect.Width == sourceRect.Width &&
        destRect.Height == sourceRect.Height && !base.tile->Is_Locked() && base.tile->Can_Lock();
    const bool exposed = pair && base.Borrowed();
    const bool tracked = pair && !exposed && typeid(*base.tile) == typeid(DSurface) &&
        typeid(*dest) == typeid(DSurface);
    // A borrowed pointer can write between pan and background restore.
    // Verify just this translated copy now, and the later copy at its use.
    if (!tracked) base.deferred.Restore();
    const bool same = exposed && !base.damage.right && base.Matches_Pixels(sourceRect, destRect.Top_Left());
    if (tracked) base.Pan(batch.terrain, pixels, pitch / 2, destRect, sourceRect, shift);
    dest->Unlock();
    if (tracked && visible.source == dest && shift == batch.pan && (shift.X || shift.Y)) {
        // Tactical swaps the two surfaces. Prior differences between them
        // are restored below. Only translate an exact old visible snapshot.
        visible.source = base.tile;
        visible.pan = shift;
        // While detached only carry the candidate rectangle. The primary
        // rechecks its own damage under the mutex in Copy_Visible_Rows.
        visible.moved = !base.damage.right && !visible.damage.right && base.restore == destRect &&
            (batch.independent || !published.visibleDamage.right) ? destRect : Rect(0, 0, 0, 0);
    } else {
        visible.source = nullptr;
    }
    const bool defer = !batch.independent && tracked && Defer_Color_Pan(destRect, shift, {pixels, pitch / 2});
    if (!defer) base.deferred.Restore();
    const auto target = tracked ? base.restore : destRect;
    if (!defer && !same && target.Is_Valid() && !dest->Blit_From(target, *TileSurface, target - shift)) {
        Flush_Sprite_Batch();
        return false;
    }
    if (same || tracked) std::swap(base.tile, base.composite);
    else base.tile = nullptr;
    std::size_t kept = 0;
    auto& input = batch.panCommands;
    // Source slots include offscreen holes. Split the existing compaction
    // at the first edited slot to obtain its exact dense index in one walk.
    const auto draws = std::span(batch.pending);
    const auto through = batch.terrain.recordedTiles;
    batch.terrain.Changed_From(0);
    // The physical Z/A addresses survive the corresponding ring pan. Only
    // color addresses move to the other backing surface. Compact in order.
    const auto compact = [&](std::span<PendingDraw> range) {
        for (auto& pending : range) {
            auto& draw = pending.command;
            if (!Contains(sourceRect, Bounds(draw))) continue;
            draw.x += shift.X;
            draw.y += shift.Y;
            pending.target.RebindColor(dest, pixels, pitch, draw.x, draw.y);
            batch.Forward(pending, {});
            if (&pending != &batch.pending[kept]) batch.pending[kept] = std::move(pending);
            ++kept;
        }
    };
    if (through && through <= draws.size() && through <= input.classified) {
        compact(draws.first(through));
        input.commands.resize((std::min)(kept, input.commands.size()));
        input.rows = batch.rows.size();
        input.words = batch.bytes.size();
        input.tables = batch.tables.size();
        input.classified = 0;
        batch.terrain.recordedTiles = input.commands.size();
        compact(draws.subspan(through));
    } else compact(draws);
    batch.pending.resize(kept);
    batch.targets = {};
    if (kept) batch.targets.Add(dest);
    return true;
}

static bool Pan_Visible_Base(Surface* dest, const Rect& target, unsigned short* color, int pitch,
    bool retained, const Rect& moved)
{
    const auto delta = batch.pan;
    batch.pan = {0, 0};
    auto& changes = published.changes;
    const auto& world = published.mapped;
    if (published.surface != dest || published.commands.empty() || !changes.previousRevision ||
        changes.scroll.planes || published.outsideMapping || !Contains(target, world) ||
        delta.X <= -world.Width || delta.X >= world.Width ||
        delta.Y <= -world.Height || delta.Y >= world.Height) return false;

    const auto src = Intersect(world, world - delta);
    const auto dst = src + delta;
    ScenePlaneScroll move{{unsigned(src.X), unsigned(src.Y), unsigned(src.X + src.Width),
        unsigned(src.Y + src.Height)}, unsigned(dst.X), unsigned(dst.Y)};
    const auto shift = [&](unsigned short* data, int stride, Point2D origin, unsigned plane) {
        const auto offset = [&](Point2D p) {
            return data + std::size_t(p.Y - origin.Y) * stride + (p.X - origin.X);
        };
        auto* from = offset(src.Top_Left());
        auto* to = offset(dst.Top_Left());
        // Only the fallback planes select a baseline using samples. They
        // still compare every mapped pixel. Retained color has an exact move.
        const auto different = [&](int y) {
            const auto i = std::size_t(y) * stride;
            return std::memcmp(from + i, to + i, (std::min)(src.Width, 32) * sizeof(*data)) != 0;
        };
        if (!(retained && plane == ScenePlaneScroll::Color) &&
            !different(src.Height / 2) && !different(0) && !different(src.Height - 1)) return;
        // Move the previous snapshot before differencing the real, potentially
        // edited rings. Vertical order protects unread rows during a diagonal pan.
        for (int i = 0; i < src.Height; ++i) {
            const auto row = std::size_t(delta.Y > 0 ? src.Height - 1 - i : i) * stride;
            std::memmove(to + row, from + row, src.Width * sizeof(*data));
        }
        move.planes |= plane;
        if (plane == ScenePlaneScroll::Color && surfaceWork) surfaceWork->blit.Add(src.Width, src.Height);
    };
    // A sparse pan leaves the resident background in place. For a dense
    // pan CPU and GPU must translate exactly the same rectangle, and no
    // unsubmitted color change may feed that translation.
    const bool translate = retained ? moved == dst && !Color_Rect(changes.color).Is_Overlapping(src) :
        !batch.terrain.id && !changes.color.right;
    if (translate) {
        if (batch.base.deferred) move.planes |= ScenePlaneScroll::Color;
        else shift(color, pitch, target.Top_Left(), ScenePlaneScroll::Color);
    }
    // Sparse Z compares old and new bands in place. Moving the entire
    // snapshot would both lose the old band mapping and copy untouched rows.
    if (!changes.depth.right && published.depthContent.right && !published.depthBands) {
        shift(published.depth.data(), published.width, {0, 0}, ScenePlaneScroll::Depth);
        if (move.planes & ScenePlaneScroll::Depth) {
            auto& content = published.depthContent;
            const Rect old(content.left, content.top, content.right - content.left, content.bottom - content.top);
            const auto moved = Intersect(old, src) + delta;
            if (moved.Is_Valid()) content.Include({unsigned(moved.X), unsigned(moved.Y),
                unsigned(moved.X + moved.Width), unsigned(moved.Y + moved.Height)});
        }
    }
    if (!changes.alpha.right && !published.alphaBands && !published.alpha.empty() &&
        !published.shroud.Source() && !Shroud_Deferred())
        shift(published.alpha.data(), published.width, {0, 0}, ScenePlaneScroll::Alpha);
    changes.scroll = move;
    return (move.planes & ScenePlaneScroll::Color) != 0;
}

template<bool terrain = false>
static void Compare_Visible_Rows(unsigned short* out, int toPitch, const unsigned short* in, int fromPitch,
    const Rect& destRect, bool world)
{
    if constexpr (!terrain) {
        if (world) FrameCost::Add(FrameCost::VisibleComparedPixels, unsigned(destRect.Width) * destRect.Height);
    }
    if (surfaceWork) surfaceWork->visibleCopy.Add(destRect.Width, destRect.Height);
    const bool packed = fromPitch == destRect.Width && toPitch == destRect.Width;
    for (int y = 0; y < destRect.Height; ++y) {
        int x = 0;
        if (world) {
            // One vectorized mismatch can skip any number of complete
            // packed rows. Never compare padding or a neighboring panel.
            const auto* first = in + std::size_t(y) * fromPitch;
            const auto count = std::size_t(destRect.Width) * (packed ? destRect.Height - y : 1);
            const auto equal = YR::Simd::EqualPrefix(first, out + std::size_t(y) * toPitch, count);
            if (equal == count) {
                if (packed) break;
                continue;
            }
            if (packed) y += static_cast<int>(equal / destRect.Width);
            x = static_cast<int>(packed ? equal % destRect.Width : equal);
        }
        Replace_Span<terrain>(out + y * toPitch + x, in + y * fromPitch + x, destRect.Width - x,
            destRect.X + x, destRect.Y + y, terrain ? batch.visible.damage : published.changes.color,
            terrain ? batch.visible.patches : published.colorPatches, nullptr, world);
    }
}

bool Copy_Visible_Rows(Surface* dest, const Rect& destRect, const Surface* source, const Rect& sourceRect,
    bool world = false)
{
    // Only the guarded HUD transfer preserves the immutable overlays on
    // both surfaces. Ordinary surface copies still resolve their dependencies.
    auto& base = world ? batch.visible : batch.sidebar;
    const bool eligible = world ? batch.terrain.id && batch.terrain.tile && batch.base.tile == batch.terrain.tile &&
        batch.base.composite == source && typeid(*batch.terrain.tile) == typeid(DSurface) : copyingSidebarHud;
    const bool track = eligible && !dest->Is_Locked() && !source->Is_Locked() &&
        typeid(*dest) == typeid(DSurface) && typeid(*source) == typeid(DSurface) &&
        !pixelBorrows.Exposed(dest) && !pixelBorrows.Exposed(source);
    const bool pan = world && (batch.pan.X || batch.pan.Y);
    const bool retained = track && base.source == source && base.area == sourceRect && (world ?
        base.pan == batch.pan && batch.reusingTerrain && published.surface == dest && published.worldCopy == destRect &&
            !published.commands.empty() && published.prefix.id == batch.terrain.id :
        sidebarCopy.target == dest && sidebarCopy.pass && sidebarCopy.pass->target == source &&
            sidebarCopy.copied == destRect && sidebarCopy.shift == destRect.Top_Left() - sourceRect.Top_Left());
    const auto moved = retained && pan && !published.visibleDamage.right && base.moved.Is_Valid() ?
        base.moved + (destRect.Top_Left() - sourceRect.Top_Left()) : Rect(0, 0, 0, 0);
    auto& pending = batch.base.deferred;
    auto& window = published.window;
    const bool rolling = world && pending && pending.copied && retained && pending.delta == batch.pan &&
        (!base.damage.right || Color_Rect(base.damage) == pending.edit) &&
        !published.visibleDamage.right && (!pan || moved.Is_Valid());
    if (world && !rolling) {
        pending.Restore();
        if (!published.Restore_Color()) return false;
    }
    if (world) {
        const auto& edit = published.visibleDamage;
        if (retained && edit.right) {
            base.Damage(source, {int(edit.left) + sourceRect.X - destRect.X,
                int(edit.top) + sourceRect.Y - destRect.Y, int(edit.right - edit.left), int(edit.bottom - edit.top)});
        }
        // Only Commit can make this exact source/destination mapping current.
        published.visibleDamage = {0, 0, published.width, published.height};
    } else if (retained && sidebarCopy.changed.Is_Valid()) {
        base.Damage(source, sidebarCopy.changed - sidebarCopy.shift);
    }
    base.source = nullptr;
    auto* out = static_cast<unsigned short*>(dest->Lock(destRect.Top_Left()));
    if (!out) return false;
    const auto* in = static_cast<const unsigned short*>(source->Lock(sourceRect.Top_Left()));
    if (in) {
        const int fromPitch = source->Stride() / 2, toPitch = dest->Stride() / 2;
        if (dest == pauseBase.owner.load(std::memory_order_relaxed)) {
            // Both private locks have succeeded. Neither pointer has escaped.
            // Only a complete edge panel leaves a single rectangular remainder.
            if (pauseBase.menu && !world && track && !published.surface && !destRect.Y && destRect.Height == dest->Get_Height()
                && (!destRect.X || destRect.X + destRect.Width == dest->Get_Width())) {
                out = pauseBase.spare.get() + destRect.X;
                pauseBase.Resume(*static_cast<DSurface*>(dest), destRect);
            } else if (pauseBase.menu) {
                pauseBase.menu = false;
            }
            auto& rest = pauseBase.remaining;
            if (rest.Is_Valid() && rest.Is_Overlapping(destRect)) {
                if (world && !retained && !pan && destRect.X == rest.X && destRect.Width == rest.Width
                    && destRect.Y <= rest.Y) {
                    // Even equal RGB565 words supersede the menu texture.
                    const auto covered = Intersect(destRect, rest);
                    published.colorPatches.Add(published.changes.color, Color_Box(covered));
                    rest.Y += covered.Height;
                    rest.Height -= covered.Height;
                    Trace_Gpu_Path("pause_base", "uncovered", 1, std::size_t(rest.Width) * rest.Height);
                } else {
                    pauseBase.Resolve();
                }
            }
        }
        const bool shifted = pan && Pan_Visible_Base(dest, destRect, out, toPitch, retained, moved);
        if (rolling && pan) {
            const auto offset = destRect.Top_Left() - sourceRect.Top_Left();
            window.Pan(pending.delta);
            // A missed submit can leave an earlier move pending. Cover
            // the new destination directly without re-comparing the world.
            if (!shifted) published.colorPatches.Add(published.changes.color, Color_Box(moved));
            // Publish each occupied cell once. Distant edits never
            // initialize, mirror or upload the space between them.
            for (auto bits = pending.occupied; bits; bits &= bits - 1) {
                const auto& r = pending.edits[std::countr_zero(bits)];
                window.Store(r + offset, pending.tile, r.Top_Left());
                published.colorPatches.Add(published.changes.color, Color_Box(r + offset));
            }
            pending.occupied = 0;
            const auto rows = window.Rows();
            pending.prior = {rows.At(offset), rows.pitch};
            pending.delta = {0, 0};
            pending.edit = {0, 0, 0, 0};
            window.active = true;
        }
        if (!retained) {
            Compare_Visible_Rows(out, toPitch, in, fromPitch, destRect, world);
        } else {
            // Only occupied buckets (at most 64), and only if their combined
            // area beats the bounding box. Clip once when recording writes.
            const auto compare = [&](ScenePlaneRect box) {
                const int x = int(box.left) - sourceRect.X, y = int(box.top) - sourceRect.Y;
                Compare_Visible_Rows(out + y * toPitch + x, toPitch, in + y * fromPitch + x, fromPitch,
                    {destRect.X + x, destRect.Y + y, int(box.right - box.left), int(box.bottom - box.top)}, true);
            };
            if (pan) {
                Outside_View(sourceRect, batch.terrain.view, [&](const Rect& r) { compare(Color_Box(r)); });
                // Skipped submissions, clipped mappings or a different
                // revision can prevent the GPU scroll. Compare the actual
                // overlap in that case and retain accumulated upload damage.
                if (!rolling && !shifted && base.moved.Is_Overlapping(sourceRect))
                    compare(Color_Box(Intersect(base.moved, sourceRect)));
            }
            if (!rolling && base.damage.right && !base.patches.SubmitSparse(base.damage, compare)) compare(base.damage);
        }
        if (track) {
            base.source = source;
            base.area = sourceRect;
            base.pan = {0, 0};
            base.moved = {0, 0, 0, 0};
            base.damage = {};
            if (!retained) base.patches.SetSize(source->Get_Width(), source->Get_Height());
        }
        source->Unlock();
    }
    dest->Unlock();
    return in != nullptr;
}

bool SpriteCopyScope::Copy_Terrain_Base()
{
    auto& base = batch.base;
    if (!batch.reusingTerrain && tracksCopies && source == TileSurface && dest == CompositeSurface &&
        sourceRect == destRect && tileClear.surface == source && compositeClear.surface == dest &&
        tileClear.color == compositeClear.color && !base.deferred &&
        typeid(*source) == typeid(DSurface) && typeid(*dest) == typeid(DSurface) &&
        !source->Is_Direct_Draw() && !dest->Is_Direct_Draw() && !source->Is_Locked() && !dest->Is_Locked() &&
        source->Can_Lock() && dest->Can_Lock() && !pixelBorrows.Exposed(source) && !pixelBorrows.Exposed(dest)) {
        auto damage = tileClear.edits;
        damage.Include(compositeClear.edits);
        const auto restore = Intersect(sourceRect, Color_Rect(damage));
        return !restore.Is_Valid() || dest->Blit_From(restore, *source, restore);
    }
    if (!tracksCopies || !batch.reusingTerrain || source != base.tile || dest != base.composite ||
        source != TileSurface || dest != CompositeSurface ||
        sourceRect != destRect || sourceRect != batch.terrain.view ||
        source->Is_Locked() || dest->Is_Locked()) return false;
    if (base.deferred) {
        // Keep edits visible to a late fallback, even if a read detaches
        // the rolling window between background copy and publication.
        if (base.deferred.edit.Is_Valid()) batch.visible.Damage(dest, base.deferred.edit);
        base.deferred.copied = true;
        return true;
    }
    if (base.Borrowed()) {
        // Only the tile escaped. Its entire view must be checked once at
        // this copy, even after Unlock. Record actual changes to the still
        // private composite so publication need not verify the view again.
        if (!base.restore.Is_Valid() && batch.visible.source == dest && Contains(batch.visible.area, destRect) &&
            !pixelBorrows.Exposed(dest) && typeid(*source) == typeid(DSurface) && typeid(*dest) == typeid(DSurface)) {
            const auto* in = static_cast<const unsigned short*>(source->Lock(sourceRect.Top_Left()));
            if (!in) return false;
            auto* out = static_cast<unsigned short*>(dest->Lock(destRect.Top_Left()));
            if (out) {
                Compare_Visible_Rows<true>(out, dest->Stride() / 2, in, source->Stride() / 2, destRect, true);
                dest->Unlock();
            }
            source->Unlock();
            return out != nullptr;
        }
        return !base.restore.Is_Valid() && !base.damage.right && base.Matches_Pixels(sourceRect, destRect.Top_Left());
    }
    if (base.restore.Is_Valid()) {
        // Keep motion separate from paints made after the pan. A translated
        // visible snapshot already accounts for this one exact restore.
        auto& visible = batch.visible;
        const auto* prior = visible.source;
        if (visible.moved == base.restore) visible.source = nullptr;
        if (!dest->Blit_From(base.restore, *source, base.restore)) return false;
        visible.source = prior;
    }
    if (!base.damage.right) return true;

    // One restore per retained background. Visit only occupied buckets (at
    // most 64) when their combined area beats one blit, never scan the view.
    bool ok = true;
    const auto restore = [&](ScenePlaneRect box) {
        const auto area = Color_Rect(box);
        if (Contains(base.restore, area)) batch.visible.Damage(dest, area);
        else if (ok) ok = dest->Blit_From(area, *source, area);
    };
    if (!base.patches.SubmitSparse(base.damage, restore)) restore(base.damage);
    return ok;
}

static void Finish_Software_Repair()
{
    published.incomplete = {0, 0, 0, 0};
    // A failed HUD lock leaves a pending independent pass for the next
    // access. It no longer has a corresponding published suffix.
    if (sidebarCopy.pending) Materialize_Sidebar_Copy();
    if (published.bar) {
        // Publication ran out of storage after the partial copy. The
        // omitted band still owns its old picture. Transfer the compact
        // stream without allocating or painting onto the underlying base.
        auto& art = published.bar->art;
        published.publication.Replace();
        published.actors = {};
        published.render.Clear();
        published.worldCopy = art.bounds;
        published.commands = std::move(art.commands);
        published.rows = std::move(art.rows);
        published.bytes = std::move(art.bytes);
        published.tables = std::move(art.tables);
        published.indexed.Reset();
        published.bar.reset();
        published.layers.Reset();
        published.Close_Foreground();
        published.depth.clear();
        published.alpha.clear();
        published.alphaBands = 0;
        published.depthContent = {};
        published.shroud.Reset();
        published.prefix = {};
        published.mapped = Rect(0, 0, 0, 0);
        published.changes = {};
        published.uploaded = false;
    }
}

bool SpriteCopyScope::Copy_Visible_Base()
{
    if (dest != VisibleSurface || source != CompositeSurface ||
        dest->Bytes_Per_Pixel() != 2 || source->Bytes_Per_Pixel() != 2 ||
        dest->Is_Direct_Draw() || source->Is_Direct_Draw()) return false;
    if (!tracksCopies) {
        // Capture may be unavailable after device loss. Only an opaque,
        // complete replacement can recover without reading missing pixels.
        if (batch.frameActive || dest == source || published.surface != dest) return false;
        const SpritePresentScope guard(dest);
        if (!guard || published.surface != dest || !published.incomplete.Is_Valid() ||
            !Contains(destRect, published.incomplete) || destRect.Width != sourceRect.Width ||
            destRect.Height != sourceRect.Height || !Contains(dest->Get_Rect(), destRect) ||
            !Contains(source->Get_Rect(), sourceRect) ||
            !Materialize(source, &sourceRect, "software recovery")) return false;
        const SpriteLockScope prepared(dest, source);
        if (!Copy_Visible_Rows(dest, destRect, source, sourceRect, true)) return false;
        if (published.bar && Contains(destRect, published.bar->art.bounds)) published.bar.reset();
        Finish_Software_Repair();
        return true;
    }
    trackedColor = Copy_Visible_Rows(dest, destRect, source, sourceRect, true);
    if (!trackedColor && published.window.active) {
        // The software fallback needs a linear base before touching the
        // window. Let its actual locks prepare both operands again.
        tracksCopies = false;
        locks.Require_Access(dest);
        locks.Require_Access(source);
    }
    return trackedColor;
}

bool Try_Copy_Sidebar_Base(Surface& dest, const Rect& destRect, const Surface& source, const Rect& sourceRect)
{
    if (batch.independent || !batch.frameActive || &dest != VisibleSurface || &source != SidebarSurface || &source == &dest ||
        dest.Is_Direct_Draw() || source.Is_Direct_Draw() || dest.Bytes_Per_Pixel() != 2 || source.Bytes_Per_Pixel() != 2 ||
        destRect.Width != sourceRect.Width || destRect.Height != sourceRect.Height ||
        !Contains(dest.Get_Rect(), destRect) || !Contains(source.Get_Rect(), sourceRect)) return false;

    // The access scope resolves dependencies and ordinarily invalidates the
    // entire destination. Only this opaque copy can replace that conservative
    // invalidation with the actual changed spans. Retain earlier damage.
    const auto prior = published.changes.color;
    const bool hadHud = sidebarCopy.target == &dest && sidebarCopy.pass;
    published.changes.color.patches = nullptr; // Keep existing buckets intact during conservative invalidation.
    SpriteAccessScope access(&dest, destRect, &source, &sourceRect);
    // Resolving the old HUD can also write outside this copy's rectangle.
    if (!hadHud || sidebarCopy.pass) published.changes.color = prior;
    return Copy_Visible_Rows(&dest, destRect, &source, sourceRect);
}

// CPU reads retire draws, and pans replace or clip them, but the immutable
// GPU prefix still owns all earlier rows and source bytes. Only at a budget
// crossing, before forwarding, repack the live background in place. No second
// scene, re-decoding or GPU readback. A failed plan leaves all offsets intact.
namespace {
struct TerrainPacking {
    using H = TerrainHistory;
    static constexpr unsigned Block = 64; // 256 bytes, preserve packed word alignment
    std::vector<unsigned> rows, blocks;
    std::array<unsigned, 2 * H::MaxLookups> palettes;

    static bool Same_Bytes(const Batch& b, unsigned left, unsigned right, std::size_t n, std::size_t& budget)
    {
        if (left == right) return true;
        if (n > budget || (std::max)(left, right) + n > b.bytes.size() * sizeof(unsigned)) return false;
        budget -= n;
        const auto* data = reinterpret_cast<const unsigned char*>(b.bytes.data());
        return !std::memcmp(data + left, data + right, n);
    }

    // SHP clips and TMP overhangs get new byte offsets on each capture.
    // Compare stored indices or RLE and the Z cut, never live surface data.
    static bool Same_Stored_Row(const Batch& b, const SpriteRasterRow& a, SpriteRasterRow r,
        const SpriteRasterCommand& c, std::size_t& budget)
    {
        const auto image = r.rleOffset, depth = r.depthOffset;
        r.rleOffset = a.rleOffset;
        r.depthOffset = a.depthOffset;
        if (std::memcmp(&a, &r, sizeof(r)) || r.leadSkip < 0) return false;
        if (c.mode == SceneRasterMode::TerrainExtraDepth) {
            // An extra's firstColumn positions its span on screen. Unlike
            // an SHP Z cut it is not an offset into the stored depth row.
            return r.pixelCount == r.rleSize && a.depthOffset != SpriteRasterRow::FlatDepth &&
                depth != SpriteRasterRow::FlatDepth && Same_Bytes(b, a.rleOffset, image, r.pixelCount, budget) &&
                Same_Bytes(b, a.depthOffset, depth, r.pixelCount, budget);
        }
        if (r.pixelCount) return false;
        if (c.mode == SceneRasterMode::IndexedSprite && r.rleSize < unsigned(c.width)) return false;
        if (depth != a.depthOffset && (depth == SpriteRasterRow::FlatDepth || a.depthOffset == SpriteRasterRow::FlatDepth ||
            !Same_Bytes(b, a.depthOffset, depth, std::size_t(r.firstColumn) + c.width, budget))) return false;
        return Same_Bytes(b, a.rleOffset, image, r.rleSize, budget);
    }

    // A clipped diamond can acquire a fresh descriptor range on every draw.
    // Compare the entire immutable range, including coverage and both data
    // offsets. Equal screen bounds, or a match on the first row, are not enough.
    static bool Same_Material(const Batch& b, const SpriteRasterCommand& prior, SpriteRasterCommand next,
        bool sprite, std::size_t& budget)
    {
        const auto at = next.firstRow, light = next.lightOffset;
        if (!sprite) next.voxelY = SpriteRasterCommand::MaterializedLight;
        else if (next.lightStride) next.lightOffset = prior.lightOffset;
        next.firstRow = prior.firstRow;
        if (std::memcmp(&prior, &next, sizeof(next))) return false;
        if (sprite && next.lightStride && !Same_Bytes(b, prior.lightOffset, light, next.Light_Bytes(), budget)) return false;
        if (at == prior.firstRow) return true;
        const auto n = unsigned(next.height);
        if (!n || n > budget / sizeof(SpriteRasterRow) || b.rows.size() < n ||
            (std::max)(at, prior.firstRow) > b.rows.size() - n) return false;
        budget -= n * sizeof(SpriteRasterRow);
        const auto* old = b.rows.data() + prior.firstRow;
        const auto* fresh = b.rows.data() + at;
        if (next.mode == SceneRasterMode::TerrainDepth || next.mode == SceneRasterMode::Terrain)
            return !std::memcmp(old, fresh, n * sizeof(SpriteRasterRow));
        for (unsigned i = 0; i < n; ++i)
            if (!Same_Stored_Row(b, old[i], fresh[i], next, budget)) return false;
        return true;
    }

    // Blocking the entire viewport on every little tree or cliff discards
    // otherwise identical terrain at the far end of a scroll. Record only
    // bounded, screen-local writes. Modulo collisions can only retain MORE
    // commands. All stamps are one-based (the walk is capped at 32768).
    struct TerrainBarriers {
        static constexpr unsigned Side = 32, Shift = 6;
        std::uint16_t cell[Side][Side]{}, column[Side]{};
        unsigned global{};

        static bool Bounded(const SpriteRasterCommand& c)
        {
            return c.x >= 0 && c.y >= 0 && c.width > 0 && c.height > 0 &&
                c.width <= 512 && c.height <= 512 && c.x <= 16384 - c.width && c.y <= 16384 - c.height;
        }

        void Block(const SpriteRasterCommand& c, unsigned stamp)
        {
            const bool extra = c.mode == SceneRasterMode::TerrainExtraDepth && !c.Water_Material();
            const bool body = c.mode == SceneRasterMode::LitSprite || c.mode == SceneRasterMode::IndexedSprite;
            const bool shadow = c.mode == SceneRasterMode::ShadowSprite && !(c.tint >> 16);
            if ((!body && !extra && !shadow) || !Bounded(c) || c.voxelSlot != SpriteRasterCommand::NoVoxel ||
                c.voxelX || c.lightStride || (!extra && c.lightOffset) || c.emission ||
                c.emissionPaletteOffset != SpriteRasterCommand::NoShade || (c.tint & 0x40000000u)) {
                global = stamp;
                return;
            }
            for (int x = c.x >> Shift; x <= (c.x + c.width - 1) >> Shift; ++x) {
                // A facade may write a reflected row outside its own bounds
                // but never outside its X span. Reserve the entire column.
                if (body && (c.tint >> 31)) column[x % Side] = std::uint16_t(stamp);
                else for (int y = c.y >> Shift; y <= (c.y + c.height - 1) >> Shift; ++y)
                    cell[x % Side][y % Side] = std::uint16_t(stamp);
            }
        }

        bool Clear(const SpriteRasterCommand& c, unsigned since) const
        {
            if (since <= global || c.mode != SceneRasterMode::TerrainDepth || !Bounded(c)) return false;
            for (int x = c.x >> Shift; x <= (c.x + c.width - 1) >> Shift; ++x) {
                if (since <= column[x % Side]) return false;
                for (int y = c.y >> Shift; y <= (c.y + c.height - 1) >> Shift; ++y)
                    if (since <= cell[x % Side][y % Side]) return false;
            }
            return true;
        }
    };

    // Replay_Selected keeps a resolved TMP's material for untouched edges.
    // Only an accepted dry depth paint can change RGB/Z in this run and it
    // replaces the material too. Resolved dry overhangs and opaque SHPs test
    // RGB/Z without painting either. Zero indices skip the same holes in
    // both copies of an overhang. An SHP restores the same receiver only
    // between markers, so even a dry paint ends that shorter run.
    // Paired facade markers must match both the gain and the height bytes.
    // A flat dry marker reads RGB without testing Z. Between matching
    // markers the same proof applies: a tile changing RGB also replaces
    // its material. Keep actual no-Z paints as barriers.
    // Only dry depth diamonds may cross a disjoint ordinary draw. Live water,
    // wake, hull, bridge and emission still end both runs everywhere.
    bool Fold_Materials(Batch& b, const Surface* source)
    {
        if (!b.reusingTerrain || b.pending.size() > 32768) return false;
        constexpr unsigned TileBits = 13, SpriteBits = 9, Slots = (1u << TileBits) + (1u << SpriteBits);
        const auto count = unsigned(b.pending.size());
        // Reuse packing storage for one-based slots and two bits per draw.
        // Collisions only miss opportunities. Never rely on a hash match.
        constexpr unsigned Drop = 1u, Inherit = 2u, WakeOrHull = 0x40000000u;
        blocks.assign(Slots + (count + 15) / 16, 0u);
        // Even repeated aliases cannot cost more comparisons than one byte arena.
        std::size_t budget = H::MaxWords * sizeof(unsigned);
        unsigned first = count, removed = 0, barrier = 0, spriteBarrier = 0;
        TerrainBarriers covered;
        for (unsigned i = 0; i < count; ++i) {
            const auto& draw = b.pending[i];
            const auto& c = draw.command;
            const bool sprite = (c.mode == SceneRasterMode::LitSprite || c.mode == SceneRasterMode::IndexedSprite) &&
                c.Light_Only() && c.depthWrite == 1 && c.shadeOffset != SpriteRasterCommand::NoShade &&
                !(c.tint & WakeOrHull) && !c.emission &&
                ((!c.lightOffset && !c.lightStride) || (c.lightStride & SpriteRasterCommand::PairedLight)) &&
                c.emissionPaletteOffset == SpriteRasterCommand::NoShade;
            const bool tile = !c.Water_Material() &&
                ((c.Light_Only() && (Has_Terrain_Depth(c.mode) || c.mode == SceneRasterMode::Terrain)) ||
                 (c.mode == SceneRasterMode::TerrainDepth &&
                    c.voxelSlot == SpriteRasterCommand::NoVoxel && !c.voxelX && !c.voxelY));
            if (draw.target.surface != source || b.Mirror(draw).surface || draw.selection.selected ||
                draw.afterWorld || draw.voxel || draw.actorPass != ECS::ActorPass::None) {
                covered.global = barrier = spriteBarrier = i + 1;
                continue;
            }
            if (!sprite && !tile) {
                barrier = spriteBarrier = i + 1;
                covered.Block(c, barrier);
                continue;
            }
            const auto key = unsigned(c.x) * 0x9e3779b9u ^ unsigned(c.y) * 0x85ebca77u ^
                unsigned(c.width) * 0xc2b2ae3du ^ unsigned(c.height) * 0x27d4eb2fu;
            auto& slot = blocks[sprite ? (1u << TileBits) + (key >> (32 - SpriteBits)) : key >> (32 - TileBits)];
            const auto prev = slot;
            if (c.Light_Only()) slot = i + 1;
            else spriteBarrier = i + 1;
            if (sprite ? prev <= spriteBarrier : (prev <= barrier && !covered.Clear(c, prev))) continue;
            const auto old = prev - 1;
            if (!Same_Material(b, b.pending[old].command, c, sprite, budget)) continue;
            if (sprite) {
                // Only surviving draws reach TerrainHistory::Mapped below.
                // Never let a valid marker hide a foreign Z/alpha mapping.
                const auto& a = b.pending[old].target;
                const auto& next = draw.target;
                if (a.pixels != next.pixels || a.depth != next.depth || a.alpha != next.alpha ||
                    a.pitch != next.pitch || a.depthStride != next.depthStride || a.alphaStride != next.alphaStride) continue;
            }
            blocks[Slots + old / 16] |= Drop << (2 * (old % 16));
            if (!c.Light_Only()) {
                // A later CPU read must retain the inherited marker even
                // if the player has since turned ground effects off.
                blocks[Slots + i / 16] |= Inherit << (2 * (i % 16));
                slot = 0;
            }
            first = (std::min)(first, old);
            ++removed;
        }
        // Keep at least 1/8 of the existing growth allowance free. If
        // another clean-up would be imminent, take the usual redraw now.
        const auto limit = b.terrain.GrowthLimit();
        if (!removed || count - removed > b.terrain.initialCommands + limit - limit / 8) return false;
        b.terrain.Changed_From(first);
        auto kept = first;
        for (auto i = first + 1; i < count; ++i) {
            const auto flags = blocks[Slots + i / 16] >> (2 * (i % 16));
            if (flags & Drop) continue;
            if (flags & Inherit) b.pending[i].retainTerrainMaterial = true;
            b.pending[kept++] = std::move(b.pending[i]);
        }
        b.pending.resize(kept);
        return true;
    }

    // Store_Table appends nonempty snapshots in offset order. A converter can
    // have several versions at the same address, so match the exact offset.
    static std::size_t Index(const Batch& b, unsigned offset)
    {
        return std::lower_bound(b.lookups.begin(), b.lookups.end(), offset,
            [](const SpriteTables& t, unsigned value) { return t.offset < value; }) - b.lookups.begin();
    }

    bool Mark_Table(const Batch& b, unsigned offset)
    {
        const auto index = Index(b, offset);
        if (index == b.lookups.size() || b.lookups[index].offset != offset) return false;
        palettes[index] = 1;
        return true;
    }

    void Move_Tables(Batch& b, unsigned size)
    {
        unsigned kept = 0;
        const bool paired = b.indexed.Matches(b.tables);
        if (!paired) b.indexed.Reset();
        for (unsigned i = 0; i < b.lookups.size(); ++i) {
            if (!palettes[i]) continue;
            auto& t = b.lookups[i];
            const auto next = palettes[i] - 1;
            if (next != t.offset) std::memmove(b.tables.data() + next, b.tables.data() + t.offset,
                t.size * sizeof(unsigned));
            if (paired) b.indexed.Relocate(next, t.offset, t.size);
            t.offset = next;
            if (kept != i) b.lookups[kept] = std::move(t);
            ++kept;
        }
        b.lookups.resize(kept);
        b.tables.resize(size);
        if (paired) b.indexed.Trim(b.tables);
    }

    bool Mark(unsigned offset, unsigned length, std::size_t size)
    {
        if (offset >= size || length > size - offset) return false;
        const unsigned first = offset / (4 * Block);
        const unsigned last = (offset + (length ? length - 1 : 0)) / (4 * Block);
        blocks[first] = 1;
        if (first != last) std::fill(blocks.begin() + first + 1, blocks.begin() + last + 1, 1u);
        return true;
    }

    bool Pack(Batch& b, unsigned pressure)
    {
        // Bound even the scratch space for a pathological one-frame burst.
        const bool spans = pressure & (H::Rows | H::Words);
        const bool tables = pressure & (H::Tables | H::Lookups);
        if (b.rows.size() > 2 * H::MaxRows || b.bytes.size() > 2 * H::MaxWords ||
            b.lookups.size() > palettes.size() || b.tables.size() > 2 * H::MaxTables) return false;
        if (tables) std::fill_n(palettes.begin(), b.lookups.size(), 0u);
        rows.assign(spans ? b.rows.size() : 0, 0);
        blocks.assign(spans ? (b.bytes.size() + Block - 1) / Block : 0, 0);
        const auto size = b.bytes.size() * sizeof(unsigned);
        unsigned live = 0;
        for (const auto& draw : b.pending) {
            const auto& c = draw.command;
            const bool terrain = Is_Terrain(c.mode);
            // Ordered streams can refer to hidden headers/cropped edge state.
            // Leave those and unknown layouts on the existing redraw path.
            if (draw.voxel || c.Ordered_RLE() || (!terrain && c.mode != SceneRasterMode::LitSprite &&
                c.mode != SceneRasterMode::IndexedSprite && c.mode != SceneRasterMode::ShadowSprite &&
                !Is_Blend(c.mode)) || c.firstRow >= b.rows.size() || c.height <= 0 ||
                unsigned(c.height) > b.rows.size() - c.firstRow) return false;
            if (tables && c.mode != SceneRasterMode::ShadowSprite &&
                (!Mark_Table(b, c.paletteOffset) ||
                 (c.emissionPaletteOffset != SpriteRasterCommand::NoShade && !Mark_Table(b, c.Emission_Table())) ||
                 (c.shadeOffset != SpriteRasterCommand::NoShade && !Mark_Table(b, c.shadeOffset)))) return false;
            if (!spans) continue;
            if (c.lightStride && !Mark(c.lightOffset,unsigned(c.Light_Bytes()),size)) return false;
            for (unsigned i = c.firstRow; i < c.firstRow + unsigned(c.height); ++i) {
                if (rows[i]) continue; // Shared diamond rows have the same source ranges.
                if (++live > H::MaxRows) return false;
                rows[i] = 1;
                const auto& r = b.rows[i];
                if (!Mark(r.rleOffset, r.rleSize, size)) return false;
                if (terrain && c.Masked_Tile() && r.pixelCount) {
                    const unsigned bit = r.Water_Bit();
                    if (!Mark(bit / 8, ((bit & 7u) + r.pixelCount + 7) / 8, size)) return false;
                    rows[i] = 2;
                }
                // A horizontal RLE cut retains the original Z start.
                if (r.depthOffset != SpriteRasterRow::FlatDepth &&
                    !Mark(r.depthOffset, terrain ? r.pixelCount : r.firstColumn + c.width, size)) return false;
            }
        }
        unsigned words = 0;
        const auto count = unsigned(b.bytes.size());
        for (unsigned i = 0; i < blocks.size(); ++i) {
            if (!blocks[i]) continue;
            blocks[i] = words + 1;
            words += (std::min)(Block, count - i * Block);
        }
        if (words > H::MaxWords) return false;
        unsigned entries = 0;
        if (tables) {
            unsigned kept = 0;
            for (unsigned i = 0; i < b.lookups.size(); ++i) {
                if (!palettes[i]) continue;
                palettes[i] = entries + 1;
                entries += b.lookups[i].size;
                if (++kept > H::MaxLookups || entries > H::MaxTables) return false;
            }
        }

        // No allocation or rejection beyond here. Move consecutive live blocks
        // as one range. Overlapping source spans retain their relative offsets.
        for (unsigned i = 0; i < blocks.size();) {
            if (!blocks[i]) { ++i; continue; }
            const auto start = i++;
            while (i < blocks.size() && blocks[i]) ++i;
            const auto from = start * Block, to = blocks[start] - 1;
            if (from != to) std::memmove(b.bytes.data() + to, b.bytes.data() + from,
                ((std::min)(count, i * Block) - from) * sizeof(unsigned));
        }
        if (spans) b.bytes.resize(words);
        const auto remap = [&](unsigned offset) {
            return (blocks[offset / (Block * 4)] - 1) * 4 + offset % (Block * 4);
        };
        unsigned next = 0;
        for (unsigned i = 0; i < rows.size(); ++i) {
            if (!rows[i]) continue;
            auto r = b.rows[i];
            r.rleOffset = remap(r.rleOffset);
            if (rows[i] == 2) {
                const unsigned bit = r.Water_Bit();
                r.Bind_Water(remap(bit / 8) * 8 + (bit & 7u));
            }
            if (r.depthOffset != SpriteRasterRow::FlatDepth) r.depthOffset = remap(r.depthOffset);
            rows[i] = next;
            b.rows[next++] = r;
        }
        if (spans) b.rows.resize(next);
        for (auto& draw : b.pending) {
            auto& c = draw.command;
            if (spans) c.firstRow = rows[c.firstRow];
            if (spans && c.lightStride) c.lightOffset=remap(c.lightOffset);
            if (tables && c.mode != SceneRasterMode::ShadowSprite) {
                if (c.emissionPaletteOffset != SpriteRasterCommand::NoShade)
                    c.emissionPaletteOffset = (palettes[Index(b, c.Emission_Table())] - 1) |
                        (c.emissionPaletteOffset & SpriteRasterCommand::BuildingEmission);
                c.paletteOffset = palettes[Index(b, c.paletteOffset)] - 1;
                if (c.shadeOffset != SpriteRasterCommand::NoShade)
                    c.shadeOffset = palettes[Index(b, c.shadeOffset)] - 1;
            }
        }
        if (tables) Move_Tables(b, entries);
        return true;
    }
};

void Save_Terrain(Batch& b, const Surface* source, const Surface* dest, const Rect& area)
{
    auto& history = b.terrain;
    const auto pressure = history.Pressure(b);
    const auto rows = unsigned(b.rows.size()), words = unsigned(b.bytes.size());
    if (FrameCost::active) {
        using namespace FrameCost;
        metrics[TerrainPressure] |= pressure;
        metrics[TerrainCommands] = unsigned(b.pending.size());
        metrics[TerrainGrowth] = history.id && b.pending.size() > history.initialCommands ?
            unsigned(b.pending.size() - history.initialCommands) : 0;
        metrics[TerrainRows] = rows;
        metrics[TerrainWords] = words;
        metrics[TerrainTables] = unsigned(b.tables.size());
        metrics[TerrainLookups] = unsigned(b.lookups.size());
    }
    if (pressure && history.id && !b.pending.empty() && !(pressure & TerrainHistory::Commands)) {
        FrameCost::Timer timer(FrameCost::TerrainCompact);
        static thread_local TerrainPacking scratch;
        try {
            // A busy viewport can hit both limits in one tick. Fold first
            // so Pack only relocates rows still reachable from live draws.
            // If packing fails, the shortened stream is still valid and
            // Save rejects it under the original absolute limits.
            const auto storage = pressure & ~TerrainHistory::Growth;
            if ((!(pressure & TerrainHistory::Growth) || scratch.Fold_Materials(b, source)) &&
                (!storage || scratch.Pack(b, storage))) {
                if (storage) history.New_Stream();
                FrameCost::Add(FrameCost::TerrainCompactions);
                FrameCost::Add(FrameCost::TerrainReclaimedRows, rows - unsigned(b.rows.size()));
                FrameCost::Add(FrameCost::TerrainReclaimedWords, words - unsigned(b.bytes.size()));
            }
        } catch (const std::bad_alloc&) {
            // Save rejects the original over-budget stream for the next frame.
        }
    }
    history.Save(b, source, dest, area);
}
} // namespace

void SpriteCopyScope::Commit()
{
    if (!tracksCopies) return;
    if (batch.capture.world && batch.capture.world != ECS::WorldLifetime()) {
        Sync_Producer_World();
        return;
    }
    if (destinationVersion || dest == VisibleSurface) {
        // A reentrant copy can publish a successor at the same address.
        // Neither the old commit nor its low-memory repair owns that image.
        if (dest != VisibleSurface || destinationVersion != published.publication.Version() ||
            published.publication.Detached()) return;
        // A scoped blit can re-enter the engine after preparation. Never
        // tag that old capture with the replacement renderer's generation.
        if (batch.CanPublish()) {
            try {
                Publish(dest, destRect, source, sourceRect, trackedColor, published);
                if (published.incomplete.Is_Valid()) published.incomplete = {0, 0, 0, 0};
                return;
            } catch (const std::bad_alloc&) {}
        }
        published.Clear_Commands();
        published.uploaded = false;
        if (published.bar) published.bar->resident = false;
        if (sidebarCopy.target == dest && sidebarCopy.pass) sidebarCopy.pending = true;
        // One bounded repair attempt. A failed flush still owns a live suffix,
        // so the base-only blit must not be mistaken for a complete picture.
        Flush_Sprite_Batch();
        if (!published.Restore_Color() || !batch.pending.empty() || radarSource.lines ||
            !dest->Blit_From(destRect, *source, sourceRect)) {
            const bool firstFailure = !published.incomplete.Is_Valid();
            published.incomplete = destRect;
            published.window.active = false;
            batch.visible.source = nullptr;
            if (firstFailure) {
                Map.IsForceCompleteRedraw = true;
                Map.Flag_To_Redraw(GS_REDRAW_ALL);
            }
            return;
        }
        Finish_Software_Repair();
        return;
    }
    if (Shroud_Deferred() && (destRect.X != sourceRect.X || destRect.Y != sourceRect.Y)) {
        Shroud_Flush(*AlphaBuffer);
    }
    const bool background = source == TileSurface && dest == CompositeSurface && destRect == sourceRect &&
        !dest->Is_Direct_Draw() && !source->Is_Direct_Draw() && DepthBuffer && AlphaBuffer &&
        dest->Bytes_Per_Pixel() == 2 && source->Bytes_Per_Pixel() == 2 &&
        Contains(DepthBuffer->Get_Bounds(), sourceRect) && Contains(AlphaBuffer->Get_Bounds(), sourceRect);
    if (background) {
        tileClear = compositeClear = {};
        terrainHandoff.Copied(source, dest, sourceRect);
        // Save replaces the mapping. Compare the old one first. A pan,
        // readback, intervening copy or packing can also shorten this prefix
        // through Changed_From, including during Save_Terrain itself.
        batch.terrain.detachedTiles = Reattachable_Tiles(dest, destRect, source, sourceRect);
        Save_Terrain(batch, source, dest, sourceRect);
    } else Damage_Terrain_Base(dest, destRect);
    if (!background && !batch.MayTouch(source)) return;
    const bool expired = background && !batch.terrain.tile;
    if (expired) FrameCost::Add(FrameCost::TerrainBudgetDrops);
    if (!background || expired) batch.terrain.Changed_From(0);
    // Leading unchanged TMPs still refer to the shared destination slot.
    // Revalidate only the tail. Preserve water/light cutoffs strictly inside
    // the surviving prefix; a changed first marker must be found afresh.
    const auto skip = batch.terrain.detachedTiles;
    batch.terrain.detachedTiles = 0;
    auto forwarded = skip;
    auto firstResolvedWater = batch.terrain.firstResolvedWater < skip ? batch.terrain.firstResolvedWater : SIZE_MAX;
    auto firstResolvedTile = batch.terrain.firstResolvedTile < skip ? batch.terrain.firstResolvedTile : SIZE_MAX;
    if (!batch.pending.empty()) batch.targets.Add(dest);
    for (auto& pending : std::span(batch.pending).subspan(skip)) {
        if (pending.target.surface != source || !Contains(sourceRect, Bounds(pending.command))) {
            if (background) {
                batch.terrain.tile = nullptr;
                // A clipped-out draw must never inherit the new binding.
                if (pending.terrainCopy) batch.Forward(pending, batch.Mirror(pending));
            }
            continue;
        }
        if (background && batch.terrain.tile && !batch.terrain.Mapped(pending)) batch.terrain.tile = nullptr;
        if (background && &pending == batch.pending.data() + forwarded && Is_Terrain(pending.command.mode)) {
            // Track both cache boundaries while already forwarding these tiles.
            if (pending.command.Light_Only()) {
                if (firstResolvedTile == SIZE_MAX) firstResolvedTile = forwarded;
                if (firstResolvedWater == SIZE_MAX && pending.command.Water_Material())
                    firstResolvedWater = forwarded;
            }
            ++forwarded;
        }
        if (background) {
            pending.terrainCopy = true;
        } else {
            batch.Forward(pending, {dest, pending.command.x + destRect.X - sourceRect.X,
                pending.command.y + destRect.Y - sourceRect.Y});
        }
    }
    if (background) {
        batch.terrainDestination = batch.pending.empty() ? nullptr : dest;
        batch.terrain.forwarded = batch.terrain.tile ? forwarded : 0;
        batch.terrain.firstResolvedWater = firstResolvedWater;
        batch.terrain.firstResolvedTile = firstResolvedTile;
        batch.base.Begin(expired ? source : batch.terrain.tile, dest, sourceRect, expired);
    }
}

// Release can time out while the window borrows a frame. Coalesce resets,
// then invalidate under the mutex before another submission can reuse it.
std::atomic<bool> pendingDeviceReset{};

static void Invalidate_Scene_Device() noexcept
{
    worldFrame.Reset();
    // Keep CPU planes, HUD art and frozen commands for reconstruction.
    if (published.chrono) published.chrono->Release_Device();
    if (batch.chrono && batch.chrono != published.chrono) batch.chrono->Release_Device();
    if (chronoCue.frozen && chronoCue.frozen != batch.chrono && chronoCue.frozen != published.chrono)
        chronoCue.frozen->Release_Device();
    published.shroud.Release_Device();
    published.Invalidate_Resident_Planes();
}

bool Sprite_Raster_In_Flight() noexcept
{
    return rasterInFlight.load(std::memory_order_acquire) != 0;
}

bool Stage_World_Geometry(Dx11Presenter& presenter, WorldGeometry& geometry) noexcept
{
    // The draw scope has finished. Its window may still own the recursive
    // mouse handoff. Never wait for a secondary lock just to speculate.
    if (!Game_Display_Owner() || !VisibleSurface || !UseSealedFrame() || batch.frameActive || copyScope ||
        geometry.Ticket() || pendingDeviceReset.load(std::memory_order_acquire)) return false;
    void* mutex{};
    if (!Acquire_Mouse_Mutex(mutex, 0)) return false;
    struct Release { void* handle; ~Release() { if (handle) ReleaseMutex(handle); } } release{mutex};
    if (published.surface != VisibleSurface || published.uploaded || !published.terrain ||
        published.incomplete.Is_Valid() || published.chrono || published.outsideMapping ||
        (pauseBase.owner == VisibleSurface && pauseBase.remaining.Is_Valid()) ||
        (sidebarCopy.pending && sidebarCopy.target == VisibleSurface) ||
        (published.bar && !published.bar->attached &&
            (!published.bar->resident || !published.changes.previousRevision || !presenter.Retains_Sprite_Scene())) ||
        !presenter.Can_Stage_Bins(published.width, published.height, published.commands.size(), published.rows.size()))
        return false;
    // Move the one existing miss-only footprint capture ahead of Logic.AI.
    // No paint damage, submission revision, stream or CPU pixels are taken.
    FrameCost::Timer cost(FrameCost::RasterPrepare);
    return geometry.Begin(published.publication, RenderDevicePublication::Read().generation,
        published.changes.previousRevision, published.width, published.height, published.commands);
}

SpritePresentScope::SpritePresentScope(const Surface* surface)
{
    if (surface && (Scene_Enabled() || Sprite_Raster_In_Flight() || Published_Endpoint(surface)))
        acquired = Acquire_Mouse_Mutex(mutex, 100);
}

SpritePresentScope::~SpritePresentScope()
{
    if (mutex) ReleaseMutex(mutex);
}

void Release_Sprite_Device() noexcept
{
    batch.capture.device = 0;
    terrainHandoff.Invalidate();
    Sync_Producer_World();
    if (sidebarInput) {
        sidebarInput = nullptr;
        Materialize_Sidebar_Source();
    }
    batch.base.deferred.Restore();
    batch.visible.source = nullptr;
    batch.base.tile = nullptr;
    const SpritePresentScope guard(VisibleSurface);
    if (!guard || !VisibleSurface) {
        pendingDeviceReset.store(true, std::memory_order_release);
        return;
    }
    pendingDeviceReset.store(false, std::memory_order_relaxed);
    Invalidate_Scene_Device();
}

// The window already holds the mouse mutex. Rebuild the borrowed spans
// after attaching the bar, which can reallocate any of the backing vectors.
HRESULT PublishedScene::Submit_Locked(Dx11Presenter& presenter, Rgb565FrameView frame,
    const PauseStorage& pause, PendingWorldRaster* pending)
{
    auto* mask = shroud.Source();
    const auto color = window.Input(frame, changes.color);
    const bool hasPause = pause.remaining.Is_Valid() && pause.owner == VisibleSurface;
    const auto submit = [&]() {
        const auto target = WorldFrameTarget::Current(width, height);
        if (tables.empty() && (target.rgb888 || PaletteBank888::Active()) && !indexed.Matches(tables))
            indexed.BindBase(tables);
        const auto* radar = commands.size() > hudStart ? Sidebar_Radar() : nullptr;
        if (UseSealedFrame()) {
            HRESULT status;
            if (pending && &pending->presenter == &presenter) {
                if (worldFrame.Seal(*this, color, hasPause, target,
                        std::exchange(pending->geometry, nullptr))) {
                    pending->ticket = worldFrame.Ticket();
                    YR_VXL_ADD(world_copy_bytes, worldFrame.CopiedBytes());
                    rasterInFlight.store(pending->ticket.serial, std::memory_order_release);
                    return S_OK; // Accepted for this paint, not yet uploaded.
                }
            } else if (worldFrame.TrySubmit(*this, color, hasPause, target, status,
                [&](const SpriteRasterInput& input, const SceneColors888* colors) {
                    return presenter.Submit_Sprite_Scene(input, colors, &worldFrame.Presentation());
                })) return status;
        }
        const auto settings = target.Presentation();
        const auto view = CaptureWorldView(*this);
        const bool usePasses = render.count && !hasPause && !chrono && !outsideMapping &&
            publication.Current() && CurrentPasses(view, render, target);
        const SpriteRasterInput input{width, height, {}, {}, commands, rows, bytes, tables, projections,
            {color.pixels, color.pitch, depth,
                mask ? std::span<const unsigned short>{} : std::span<const unsigned short>(alpha), changes, mask,
                depthContent, view.bounds, prefix, Kept_Color(),
                hasPause ? pause.spare.get() : nullptr, hasPause ? Color_Box(pause.remaining) : ScenePlaneRect{}},
            radar,
            chrono ? chrono->Resolve(presenter) : ChronoView{}, view.camera,
            usePasses ? &render : nullptr, nullptr, hasPause ? MotionPublication{} : MovingScene()};
        return presenter.Submit_Sprite_Scene(input, indexed.Matches(tables) ? &indexed : nullptr, &settings);
    };
    Prepare_Bar(presenter.Retains_Sprite_Scene());
    const auto version = publication.Version();
    const auto layerVersion = layers.Revision();
    const HRESULT result = submit();
    if (result != Dx11Presenter::MissingSpriteOutput || !bar || bar->attached ||
        version != publication.Version() || layerVersion != layers.Revision() ||
        !publication.Current() || !surface.load(std::memory_order_acquire))
        return result;
    Attach_Bar();
    return submit();
}

// Commit exactly once. A lease still owns the publication when this runs
// after unlock. The scene mutex provides the same exclusion for direct draws.
static void Finish_Sprite_Attempt(HRESULT result, std::uint64_t attempt,
    std::int64_t start, std::int64_t ready = 0) noexcept
{
    const auto area = std::size_t(published.width) * published.height;
    const bool changed = attempt != 0;
    if (changed) {
        if (published.bar) published.bar->resident = result == S_OK;
        if (result == S_OK) published.changes = {0, attempt};
    }
    published.uploaded = result == S_OK;
    if (auto* motion = ECS::RenderMotion::active)
        motion->Uploaded(changed && published.uploaded ? published.MotionSource() : ECS::MotionPublication{});
    const auto count = published.commands.size();
    if (changed && result == S_OK) FrameCost::Add(FrameCost::SceneCommands, static_cast<unsigned>(count));
    Trace_Gpu_Path("scene", changed ? "submit" : "redraw", count, area, result);
    if (auto* file = Trace(); file && RasterUploadTrace::Current()) {
        LARGE_INTEGER end{}, frequency{};
        QueryPerformanceCounter(&end);
        auto& u = *RasterUploadTrace::Current();
        const auto dispatch = u.ReadDispatch();
        QueryPerformanceFrequency(&frequency);
        const double elapsed = 1000000.0 * (end.QuadPart - start) / frequency.QuadPart;
        const double locked = ready ? 1000000.0 * (ready - start) / frequency.QuadPart : elapsed;
        std::size_t lit = 0, shadow = 0, spotlight = 0, blend = 0, spark = 0, glyph = 0, indexed = 0, solid = 0;
        for (const auto& command : published.commands) {
            lit += command.mode == SceneRasterMode::LitSprite;
            shadow += command.mode == SceneRasterMode::ShadowSprite;
            spotlight += command.mode == SceneRasterMode::Spotlight;
            blend += Is_Blend(command.mode);
            spark += command.mode == SceneRasterMode::Spark;
            glyph += command.mode == SceneRasterMode::GlyphMask || command.mode == SceneRasterMode::GlyphAlpha;
            indexed += command.mode == SceneRasterMode::IndexedSprite;
            solid += command.mode == SceneRasterMode::Solid;
        }
        const char* mode = Device_Lost(result) ? "device_lost" :
            ready && result == E_ABORT ? "raster_revoked" : ready && FAILED(result) ? "raster_retry" :
            result == S_FALSE ? "skipped" : FAILED(result) ? "cpu" : changed ? "gpu" : "gpu_reuse";
        const unsigned shroud = changed && result == S_OK && published.shroud.Source() != nullptr;
        const auto pips = changed && result == S_OK && published.commands.size() > published.hudStart
            ? published.commands.size() - published.hudStart : std::size_t{0};
        // Bounds describe the conservative Z extent, not a count of non-far samples.
        const char* zSource = published.depth.empty() ? "far" : "explicit";
        const char* aSource = published.shroud.Source() ? "shroud" :
            published.alpha.empty() ? "neutral" : "explicit";
        const unsigned sealed = worldFrame.Captured(attempt);
        const auto stamp = FrameCost::active ? FrameCost::CaptureScene() : FrameCost::SceneSample{};
        const double microseconds = 1000000.0 / frequency.QuadPart;
        std::fprintf(file, "%s,%zu,%zu,%.3f,%zu,%zu,%zu,%zu,%zu,%zu,%zu,%zu,%zu,%zu,%zu,%zu,%u,%zu,%s,%u,%s,%u,%zu,%u,%.3f,%zu,%.3f,%zu,%.3f,"
            "%lu,%u,%u,%s,%s,%u,%zu,%.3f,%zu,%.3f,%lld,%zu,%.3f,%lld,%lld,%lld,%zu,%.3f,%lld,%zu,%.3f,%lld,"
            "%lld,%llu,%lld,%llu,%lld,%llu,%lld,%llu,%lld,%llu,%lld,%llu,%lld,%llu\n", mode, count, area, elapsed,
            lit, shadow, published.foreground, published.foregroundLit,
            spotlight, published.terrain, published.voxels.size(), blend, spark, glyph, indexed, solid, shroud, pips,
            zSource, published.depthContent.Area(), aSource, sealed, sealed ? worldFrame.CopiedBytes() : 0,
            unsigned(ready != 0), locked, u.images.bytes, u.images.ticks * microseconds, u.tables.bytes, u.tables.ticks * microseconds,
            GetCurrentProcessId(), FrameCost::active ? stamp.batch + 1u : 0u, stamp.frame,
            u.prior, u.selection, u.slot, u.spareBytes, u.probeTicks * microseconds,
            u.commands.bytes, u.commands.ticks * microseconds, u.commands.cycles,
            u.rows.bytes, u.rows.ticks * microseconds, u.rows.cycles, u.images.cycles, u.tables.cycles,
            u.bins.bytes, u.bins.ticks * microseconds, u.bins.cycles, u.high.bytes, u.high.ticks * microseconds, u.high.cycles,
            dispatch.switches, dispatch.reasons, u.commands.dispatch.switches, u.commands.dispatch.reasons,
            u.rows.dispatch.switches, u.rows.dispatch.reasons, u.images.dispatch.switches, u.images.dispatch.reasons,
            u.tables.dispatch.switches, u.tables.dispatch.reasons, u.bins.dispatch.switches, u.bins.dispatch.reasons,
            u.high.dispatch.switches, u.high.dispatch.reasons);
        if (!Fast_Gpu_Trace()) std::fflush(file);
    }
}

static void Release_Raster_Ticket(WorldTicket ticket) noexcept
{
    auto serial = ticket.serial;
    rasterInFlight.compare_exchange_strong(serial, 0, std::memory_order_release);
}

PendingWorldRaster::~PendingWorldRaster()
{
    if (!ticket || rasterInFlight.load(std::memory_order_acquire) != ticket.serial) return;
    if (dispatched) {
        // The worker still owns the spans. Returning them before the join
        // would allow the next publication to overwrite a live packet.
        PendingSceneComposition discarded;
        Collect(discarded, true);
        return;
    }
    if (worldFrame.ReturnTo(published, ticket, E_ABORT) != WorldReturn::Ignored) Release_Raster_Ticket(ticket);
}

static bool Raster_Owned(WorldTicket ticket) noexcept
{
    return ticket && rasterInFlight.load(std::memory_order_acquire) == ticket.serial && worldFrame.Owns(ticket);
}

static bool Raster_Current(WorldTicket ticket) noexcept
{
    return renderBudget.useGPU && published.publication.Holds(ticket) && published.changes.revision == ticket.revision &&
        published.surface.load(std::memory_order_acquire) && !pendingDeviceReset.load(std::memory_order_acquire);
}

bool PendingWorldRaster::Current() const noexcept
{
    return Raster_Owned(ticket) && Raster_Current(ticket) && worldFrame.MatchesCurrent();
}

bool PendingWorldRaster::Dispatch(PendingWorldRaster& pending) noexcept
{
    // Upload tracing reads the calling thread's query record and command list.
    // Preserve its synchronous semantics rather than handing the trace to a worker.
    if (dispatched || pending || &pending.presenter != &presenter ||
        traceStart || !Raster_Owned(ticket) || !Raster_Current(ticket)) return false;
    if (!worldFrame.Dispatch(ticket, [&](const SpriteRasterInput& input, const SceneColors888* colors) {
            return presenter.Begin_World_Raster(input, colors, worldFrame.Presentation());
        })) return false;
    pending.ticket = std::exchange(ticket, {});
    pending.dispatched = true;
    return true;
}

HRESULT PendingWorldRaster::Collect(PendingSceneComposition& composite, bool cancel) noexcept
{
    if (!dispatched || !Raster_Owned(ticket)) return E_UNEXPECTED;
    const auto active = std::exchange(ticket, {});
    dispatched = false;
    // No surface lock, mouse mutex or widget borrow survives until the join.
    // The frame is pinned independently of a stop or an intervening seek.
    cancel = cancel || !Raster_Current(active) || !worldFrame.MatchesCurrent();
    HRESULT result = presenter.Finish_World_Raster(composite, cancel);
    const bool accepted = worldFrame.FinishDispatch(active, result == S_OK && !cancel && Raster_Current(active));
    if (result == S_OK && !accepted) result = E_ABORT;
    const auto outcome = worldFrame.ReturnTo(published, active, result);
    if (outcome == WorldReturn::Confirmed || outcome == WorldReturn::Retry) {
        if (result == S_OK && outcome != WorldReturn::Confirmed) result = E_ABORT;
        Finish_Sprite_Attempt(result, active.revision, 0);
    } else if (!Device_Lost(result)) result = E_ABORT;
    if (result != S_OK) composite = {};
    Release_Raster_Ticket(active);
    return result;
}

HRESULT PendingWorldRaster::Submit(PendingSceneComposition& composite)
{
    if (!ticket || dispatched) return E_UNEXPECTED;
    if (!Raster_Owned(ticket)) {
        ticket = {};
        return E_ABORT;
    }
    // A nested paint cannot submit or abandon this same ticket twice.
    const auto active = std::exchange(ticket, WorldTicket{});
    struct Complete {
        WorldTicket value;
        ~Complete() {
            if (value) {
                worldFrame.ReturnTo(published, value, E_ABORT);
                Release_Raster_Ticket(value);
            }
        }
    } guard{active};
    std::optional<RasterUploadTrace> uploads;
    if (traceStart) uploads.emplace(true);
    // A destructor can revoke the primary even while its stream is in
    // flight. Only test the identity for revocation; never read surface data.
    const auto valid = [&] { return Raster_Current(active); };
    HRESULT result = E_ABORT;
    if (valid()) {
        try {
            result = worldFrame.Consume(active, worldFrame.CurrentTarget(),
                [&](const SpriteRasterInput& input, const SceneColors888* colors) {
                    return presenter.Submit_Sprite_Scene(input, colors, &worldFrame.Presentation(), &composite);
                });
        } catch (const std::bad_alloc&) {
            result = E_OUTOFMEMORY;
        }
        if (result == S_OK && !valid()) result = E_ABORT;
    }
    const auto outcome = worldFrame.ReturnTo(published, active, result);
    if (outcome == WorldReturn::Confirmed || outcome == WorldReturn::Retry) {
        if (result == S_OK && outcome != WorldReturn::Confirmed) result = E_ABORT;
        Finish_Sprite_Attempt(result, active.revision, traceStart, traceReady);
    } else if (!Device_Lost(result)) result = E_ABORT;
    if (result != S_OK) composite = {};
    guard.value = {};
    Release_Raster_Ticket(active);
    return result;
}

// A false result hands a fully materialized RGB565 source to the caller.
// Keep the failed status to force a full base upload even for cursor damage.
static bool Replay_Paint_Source(Rgb565FrameView& frame, long& result, bool switched)
{
    // Read_Window_Frame normally borrows these same pixels under an outer
    // lock. Only a detached paint view needs an independent recovery buffer.
    auto* surface = published.surface.load(std::memory_order_relaxed);
    if (!surface) return true;
    const SpriteLockScope suppress(surface);
    const bool borrowed = surface->Is_Locked();
    if (auto* pixels = static_cast<unsigned short*>(surface->Lock())) {
        const int pitch = surface->Stride() / 2;
        const bool shared = borrowed && frame.pixels == pixels &&
            frame.pitch == static_cast<std::size_t>(surface->Stride());
        if (!shared) {
            // Reserve before replay modifies the depth snapshot. On failure
            // keep the intact published scene available for the next attempt.
            try {
                published.fallback.resize(static_cast<std::size_t>(frame.width) * frame.height);
            } catch (const std::bad_alloc&) {
                surface->Unlock();
                result = E_OUTOFMEMORY;
                Trace_Gpu_Path("resource", "fallback_failed", 0, 0, result);
                return true;
            }
        }
        if (!Replay_Published(pixels, pitch, switched ? "cpu_renderer" : "submit_failed")) {
            surface->Unlock();
            result = E_OUTOFMEMORY;
            Trace_Gpu_Path("resource", "fallback_failed", 0, 0, result);
            return true;
        }
        if (!shared) {
            // A detached caller cannot keep the surface lock past this call.
            // Copy each active row once on failure, excluding stride padding.
            for (unsigned y = 0; y < frame.height; ++y) {
                std::copy_n(pixels + std::size_t(y) * pitch, frame.width,
                    published.fallback.data() + std::size_t(y) * frame.width);
            }
            frame.pixels = published.fallback.data();
            frame.pitch = static_cast<std::size_t>(frame.width) * sizeof(*pixels);
        }
        surface->Unlock();
        published.bar.reset();
        Trace_Gpu_Path(switched ? "software" : "recovery", shared ? "borrowed" : "detached",
            published.commands.size(), std::size_t(frame.width) * frame.height, result);
        if (sidebarCopy.target == surface && !sidebarCopy.pending) sidebarCopy = {};
        if (switched) {
            Retire_Publication();
            Retire_Software_Overlays(surface);
        } else published.Clear_Commands(true);
        return false;
    }
    return true;
}

bool Try_Present_Sprites(Dx11Presenter& presenter, Rgb565FrameView& frame, bool baseChanged, long& result,
    PendingWorldRaster* pending)
{
    if (!Game_Display_Owner() || Sprite_Raster_In_Flight() || published.publication.Detached()) {
        result = S_FALSE;
        return true;
    }
    if (!published.publication.Current()) Retire_Stale_View();
    if (pendingDeviceReset.load(std::memory_order_acquire) &&
        pendingDeviceReset.exchange(false, std::memory_order_acquire)) Invalidate_Scene_Device();
    if (VisibleSurface && ((published.incomplete.Is_Valid() && published.surface == VisibleSurface) ||
        (published.commands.empty() && published.window.active && !published.Restore_Color()) ||
        (sidebarCopy.pending && sidebarCopy.target == VisibleSurface &&
            !(UseSealedFrame() && !batch.frameActive && !copyScope &&
                frame.width == published.width && frame.height == published.height && Refresh_Published_Sidebar()) &&
            !Materialize_Sidebar_Copy()))) {
        result = E_FAIL;
        return true;
    }
    if (!VisibleSurface || published.commands.empty() || published.surface != VisibleSurface ||
        frame.width != published.width || frame.height != published.height) {
        if (VisibleSurface == pauseBase.owner) pauseBase.Resolve();
        published.uploaded = false;
        return false;
    }

    // A window refresh borrows raw pixels and need not go through Lock's
    // read barrier. Resolve a retained scene once, even if no logic tick
    // will issue another frame (e.g. paused immediately after a switch).
    if (!renderBudget.useGPU) {
        result = E_ABORT;
        return Replay_Paint_Source(frame, result, true);
    }

    LARGE_INTEGER start{};
    FILE* file = Trace();
    std::optional<RasterUploadTrace> uploads;
    if (file) {
        uploads.emplace(true);
        QueryPerformanceCounter(&start);
    }
    const auto version = published.publication.Version();
    const auto layerVersion = published.layers.Revision();
    const bool changed = baseChanged || !published.uploaded || !presenter.Retains_Sprite_Scene();
    std::uint64_t attempt = 0;
    if (changed) {
        // A missed presentation leaves the accumulated rectangles untouched.
        // A new scene on a different surface must never reuse a stale revision.
        static std::uint64_t revision = 0;
        if (++revision == 0) ++revision;
        auto& changes = published.changes;
        attempt = changes.revision = revision;
        if (baseChanged && published.uploaded && !changes.color.right) {
            YR_VXL_ADD(color_full_base_changed, 1);
            changes.color = {0, 0, published.width, published.height};
        }
        try {
            // A nested paint during recording can still hold an outer
            // acquisition of the mouse mutex. Keep that draw synchronous.
            result = published.Submit_Locked(presenter, frame, pauseBase,
                !batch.frameActive && !copyScope ? pending : nullptr);
        } catch (const std::bad_alloc&) {
            result = E_OUTOFMEMORY;
        }
        if (pending && *pending) {
            if (file) {
                LARGE_INTEGER ready{};
                QueryPerformanceCounter(&ready);
                pending->traceStart = start.QuadPart;
                pending->traceReady = ready.QuadPart;
            }
            return true;
        }
    } else {
        if (!published.chrono) {
            const auto clouds=cloudFrame.Read();
            presenter.Update_Clouds(clouds.time,clouds.opacity);
        }
        result = presenter.Redraw();
    }
    // A synchronous draw may pump messages. A new publication, abandoned
    // surface or nested attempt must not receive this draw's acknowledgement
    // or the software recovery writes below.
    if (version != published.publication.Version() || layerVersion != published.layers.Revision() ||
        !published.publication.Current() ||
        published.publication.Detached() || !published.surface.load(std::memory_order_acquire) ||
        (attempt && published.changes.revision != attempt)) {
        if (!Device_Lost(result)) result = S_FALSE;
        return true;
    }
    Finish_Sprite_Attempt(result, attempt, start.QuadPart);
    if (SUCCEEDED(result)) return true;
    // The presenter will reacquire the source after rebuilding. Preserve
    // the immutable scene for that retry, including its original Z plane.
    if (Device_Lost(result)) return true;

    return Replay_Paint_Source(frame, result, false);
}

// While a frame is detached, another publisher cannot acquire the
// publication or rebind any endpoint. Leave the owner drawing when only
// transient input art is being freed. Real endpoints still need the mouse
// mutex and the timeout path, including a non-owner revoking its identity.
static void Forget_Published_Surface(const Surface* surface)
{
    if (surface && Sprite_Raster_In_Flight() && Game_Display_Owner() && !Published_Endpoint(surface)) return;

    const SpritePresentScope guard(surface);
    auto* paused = pauseBase.owner.load(std::memory_order_relaxed);
    if (guard) {
        if (paused == surface || (!paused && pauseBase.spare)) pauseBase.Reset();
        if (sidebarCopy.target == surface) sidebarCopy = {};
        if (sidebarCopy.pass && sidebarCopy.pass->target == surface && !Materialize_Sidebar_Copy())
            sidebarCopy.pass->target = nullptr;
        if (published.surface == surface) Retire_Publication();
        return;
    }

    if (paused && paused == surface)
        pauseBase.owner.compare_exchange_strong(paused, nullptr, std::memory_order_relaxed);
    auto* endpoint = surface;
    sidebarDestination.compare_exchange_strong(endpoint, nullptr, std::memory_order_relaxed);
    endpoint = surface;
    sidebarOrigin.compare_exchange_strong(endpoint, nullptr, std::memory_order_relaxed);
    auto* expected = const_cast<Surface*>(surface);
    if (published.surface.load(std::memory_order_relaxed) == expected)
        published.surface.compare_exchange_strong(expected, nullptr, std::memory_order_relaxed);
}

void Forget_Sprite_Surface(const Surface* surface)
{
    terrainHandoff.Forget(surface);
    battleCapture.Forget(surface);
    if (!batch.frameActive) Sync_Producer_World();
    if (tileClear.surface == surface) tileClear = {};
    if (compositeClear.surface == surface) compositeClear = {};
    pixelBorrows.Forget(surface);
    if (surface == batch.sidebar.source || surface == VisibleSurface) batch.sidebar.source = nullptr;
    const bool checkPublication = Scene_Enabled() || Sprite_Raster_In_Flight() || Published_Endpoint(surface);
    if (surface == batch.visible.source || surface == VisibleSurface) batch.visible.source = nullptr;
    if (batch.base.Tracks(surface)) {
        batch.base.deferred.Restore();
        batch.base.tile = nullptr;
    }
    if (surface == batch.terrain.tile || surface == batch.terrain.composite) batch.terrain = {};
    if (surface == batch.terrainDestination) batch.terrainDestination = nullptr;
    if (radarSource.surface == surface) radarSource = {};
    if (sidebarPips && sidebarPips->target == surface) {
        sidebarInput = nullptr;
        sidebarPips.reset();
    }
    if (checkPublication) Forget_Published_Surface(surface);
    if (!batch.MayTouch(surface)) return;
    batch.terrain.Changed_From(0);
    // Retire primary bindings and detach mirrors in the same stable compaction.
    // Rebuild identity hints here so a reused surface address starts clean.
    batch.targets = {};
    std::size_t kept = 0;
    for (auto& pending : batch.pending) {
        if (pending.target.surface == surface) continue;
        batch.targets.Add(pending.target.surface);
        if (auto* mirror = batch.Mirror(pending).surface) {
            if (mirror == surface) batch.Forward(pending, {});
            else batch.targets.Add(mirror);
        }
        if (&pending != &batch.pending[kept]) batch.pending[kept] = std::move(pending);
        ++kept;
    }
    batch.pending.resize(kept);
}

SpriteBatchScope::SpriteBatchScope(Surface* target)
{
    if (!Sprites_Enabled() || !batch.frameActive || !target || batch.surface || !DepthBuffer || !AlphaBuffer) return;
    batch.surface = target;
    owner = true;
}

SpriteBatchScope::~SpriteBatchScope()
{
    if (owner) batch.surface = nullptr;
}

SpriteCaptureGuard::SpriteCaptureGuard(Surface& target, bool eligible)
{
    capturing = eligible && batch.surface == &target && !batch.capturing;
    if (capturing) batch.capturing = true;
}

SpriteCaptureGuard::~SpriteCaptureGuard()
{
    if (capturing) batch.capturing = false;
}

TerrainBatchScope::TerrainBatchScope(Surface* target)
{
    if (!Terrain_Enabled() || !batch.frameActive || !target || batch.terrainSurface ||
        !DepthBuffer || !AlphaBuffer) return;
    batch.terrainSurface = target;
    owner = true;
}

TerrainBatchScope::~TerrainBatchScope()
{
    if (owner) batch.terrainSurface = nullptr;
}

TerrainCaptureGuard::TerrainCaptureGuard(Surface& target, bool eligible)
{
    capturing = eligible && batch.terrainSurface == &target && !batch.capturingTerrain;
    if (capturing) batch.capturingTerrain = true;
}

TerrainCaptureGuard::~TerrainCaptureGuard()
{
    if (capturing) batch.capturingTerrain = false;
}

enum class SurfaceAccessKind { FinalPixels, CaptureBase, Prepared };

static SurfaceAccessKind Classify_Access(const Surface* surface)
{
    if ((batch.capturing && surface == batch.surface) ||
        (batch.capturingTerrain && surface == batch.terrainSurface)) return SurfaceAccessKind::CaptureBase;
    return lockScope && lockScope->Covers(surface) ? SurfaceAccessKind::Prepared : SurfaceAccessKind::FinalPixels;
}

bool Requires_Access(const Surface* surface)
{
    return Classify_Access(surface) == SurfaceAccessKind::FinalPixels;
}

static bool Resolve_Unbounded_Access(const Surface* surface)
{
    // Restoring a deferred translation is itself a write, even if the
    // following lock is refused. Retire it before looking at the planes.
    if (batch.base.deferred) Sync_Producer_World();
    if (batch.base.Tracks(surface)) {
        batch.base.deferred.Restore();
        batch.base.tile = nullptr;
    }
    if (surfaceWork) ++surfaceWork->lock.calls;
    return Materialize(surface, nullptr, "DSurface.Lock");
}

bool Flush_Before_Surface_Access(const Surface* surface)
{
    if (!Requires_Access(surface)) return true;
    pixelBorrows.Expose(surface);
    return Resolve_Unbounded_Access(surface);
}

const void* Lock_Frame_Copy(const Surface& surface, const Point2D& point)
{
    // Menus, screenshots and save thumbnails consume their addresses locally.
    // Only a native memory surface has a known Lock implementation after
    // the flush. Keep replay and all subsequent blits outside the scope.
    if (typeid(surface) != typeid(DSurface) || surface.Is_Direct_Draw() || !Requires_Access(&surface))
        return surface.Lock(point);
    if (!surface.Get_Rect().Is_Point_Within(point) || !surface.Can_Lock() ||
        !Resolve_Unbounded_Access(&surface)) return nullptr;
    const SpriteLockScope suppress(&surface);
    return surface.Lock(point);
}

bool Try_Replace_Menu_Backdrop(Surface& target, const Surface& source, const Rect& area, FrameDamage* pauseDamage)
{
    if (batch.frameActive || (!pauseDamage && published.surface != &target) || &target != VisibleSurface ||
        (&source != HiddenSurface && &source != AlternateSurface) || &target == &source ||
        !Requires_Access(&target) || !Requires_Access(&source) ||
        typeid(target) != typeid(DSurface) || typeid(source) != typeid(DSurface) ||
        !static_cast<DSurface&>(target).Uses_Window_Presentation() ||
        target.Is_Direct_Draw() || source.Is_Direct_Draw() || !area.Is_Valid()) return false;
    const auto screen = target.Get_Rect();
    if (source.Get_Rect() != screen) return false;
    // The owner-draw union can include a child outside the page. Prove
    // full replacement with the same clipping rule used for the actual blit.
    if (area != screen) {
        auto to = area, from = area;
        if (!XSurface::Clip_Software_Copy(to, screen, screen, from, screen, screen) || to != screen) return false;
    }

    // The primary and menu page are independent packed RGB565 allocations.
    // A reader must see either the intact scene or the complete new page.
    const SpritePresentScope guard(&target);
    if (!guard || target.Is_Locked() || source.Is_Locked() || !target.Can_Lock() || !source.Can_Lock()) return false;
    if (pauseDamage && !published.surface && !sidebarCopy.target && &source == AlternateSurface &&
        !pixelBorrows.Exposed(&target)) {
        // After the first pause page replaces the battlefield, repeated
        // owner draws can compare the actual primary during the required
        // copy. An escaped pointer could make both CPU pages agree while
        // the GPU still holds an old value. Keep the full blit in that case.
        *pauseDamage = Copy_Menu_Base(static_cast<DSurface&>(target), source, screen, screen);
        Request_Menu_Present(*pauseDamage);
        return true;
    }
    if (published.surface != &target || (published.commands.empty() && !published.incomplete.Is_Valid())) return false;
    if (!Resolve_Unbounded_Access(&source)) return false;
    const SpriteLockScope suppress(&target, &source);
    const auto* in = source.Lock();
    if (!in) return false;
    auto* out = target.Lock();
    if (!out) {
        source.Unlock();
        return false;
    }
    if (pauseDamage && &source == AlternateSurface && !pixelBorrows.Exposed(&target)) {
        if (auto* page = pauseBase.Open(static_cast<DSurface&>(target))) out = page;
    } else if (&target == pauseBase.owner) {
        pauseBase.Reset();
    }
    // Comparing against the raw primary would miss differences hidden by
    // GPU draws. Write every pixel and invalidate the entire window instead.
    std::memcpy(out, in, std::size_t(target.Stride()) * screen.Height);
    if (surfaceWork) surfaceWork->blit.Add(screen.Width, screen.Height);
    batch.visible.source = nullptr;
    Retire_Publication();
    if (sidebarCopy.target == &target) sidebarCopy = {};
    source.Unlock();
    target.Unlock();
    if (battleCapture.OwnsPrimary()) Cover_Battle_Presentation();
    return true;
}

void* Lock_Sprite_Pixel(const Surface& surface, const Point2D& point, PixelAccess access)
{
    // Respect a base-only inspection or a replay already in progress.
    if (!Requires_Access(&surface) || !surface.Get_Rect().Is_Point_Within(point)) return surface.Lock(point);
    const Rect area(point.X, point.Y, 1, 1);
    const SpriteLockScope suppress(&surface);
    // Get_Pixel returns a value. Replay records any real writes to both
    // backing surfaces, including predecessors outside the requested pixel.
    if (access == PixelAccess::Write) {
        if (batch.base.deferred && !batch.frameActive) Sync_Producer_World();
        Damage_Terrain_Base(&surface, area);
    }
    if (!Materialize(&surface, &area, access == PixelAccess::Read ? "XSurface.Get_Pixel" : "XSurface.Put_Pixel"))
        return nullptr;
    return surface.Lock(point);
}

bool Is_Sprite_Capture_Active(const Surface* surface)
{
    return batch.surface && batch.surface == surface && !batch.capturing;
}

// A full TMP tile can occur thousands of times at different positions and
// heights. Both the shader and replay take baseZ from the command. Check the
// spans they actually read, including both stream offsets. The hint may have
// survived a pan, failed append, stream reset or an unrelated map.
static bool Same_Diamond_Rows(unsigned first, const TerrainDiamond& diamond,
    unsigned indices, unsigned depth, unsigned water)
{
    if (first >= batch.rows.size() || batch.rows.size() - first < TerrainDiamondRows) return false;
    for (unsigned y = 0; y < TerrainDiamondRows; ++y) {
        const auto& row = diamond.rows[y];
        const auto& saved = batch.rows[first + y];
        if (saved.firstColumn != row.firstColumn || saved.pixelCount != row.pixelCount || saved.rleSize != row.pixelCount ||
            saved.rleOffset != indices + row.sourceOffset ||
            (water == SpriteRasterRow::FlatDepth ? saved.baseZ < 0 : saved.Water_Bit() != water + row.sourceOffset) ||
            saved.depthOffset != (depth == SpriteRasterRow::FlatDepth ? depth : depth + row.sourceOffset))
            return false;
    }
    return true;
}

// (shade | 255) < paletteSize iff the high byte names a complete
// 256-entry bank. Low bytes are arbitrary, including on custom palettes.
static bool All_Shades_Fit(const unsigned short* shades, int paletteSize)
{
    if (paletteSize >= 65536) return true;
    const auto* p = reinterpret_cast<const __m128i*>(shades);
    auto peak = _mm_setzero_si128();
    for (int i = 0; i < 256 / 8; i += 4) {
        const auto a = _mm_max_epu8(_mm_loadu_si128(p + i), _mm_loadu_si128(p + i + 1));
        const auto b = _mm_max_epu8(_mm_loadu_si128(p + i + 2), _mm_loadu_si128(p + i + 3));
        peak = _mm_max_epu8(peak, _mm_max_epu8(a, b));
    }
    const auto last = _mm_set1_epi16(static_cast<short>((paletteSize >> 8) - 1));
    return !_mm_movemask_epi8(_mm_cmpgt_epi16(_mm_srli_epi16(peak, 8), last));
}

static bool Queue_Terrain(const TerrainDraw& draw, const Rect& area, const TerrainDiamond* diamond,
    int imageStride)
{
    if (!batch.capturingTerrain || draw.dest != batch.terrainSurface || !draw.destPixels || !draw.indices ||
        !draw.alpha || !draw.shadeTable || !draw.palette || draw.paletteSize < 256 ||
        draw.dest->Bytes_Per_Pixel() != sizeof(unsigned short) || draw.pitch < 2 * draw.dest->Get_Width()) return false;

    const auto& aBounds = AlphaBuffer->Get_Bounds();
    const auto& zBounds = DepthBuffer->Get_Bounds();
    // Both the tile's per-row pointers and the scene upload must address the same ring pixels.
    if (!Contains(draw.dest->Get_Rect(), area) ||
        !Contains({0, aBounds.Y, aBounds.Width, aBounds.Height}, area) ||
        !Contains({0, zBounds.Y, zBounds.Width, zBounds.Height}, area) ||
        draw.alphaStride != aBounds.Width ||
        reinterpret_cast<RasterBufferAddress>(draw.alpha) !=
            Shroud_Offset(*AlphaBuffer, {area.X, area.Y - aBounds.Y}, area.Width, area.Height, true)) return false;
    if (draw.zShape && (!draw.depth || draw.depthStride != zBounds.Width ||
        reinterpret_cast<RasterBufferAddress>(draw.depth) !=
            DepthBuffer->Get_Buffer_Offset({area.X, area.Y - zBounds.Y}))) return false;

    const auto rowAt = [&](int y) -> TerrainDiamondRow {
        return diamond ? diamond->rows[y] : TerrainDiamondRow{0, static_cast<unsigned>(area.Width), 0};
    };

    const bool deferred = Shroud_Deferred();
    // Deferred lighting requires all 256 entries. For a full diamond the
    // same 32 vector loads replace up to 900 dependent shade lookups. With
    // live alpha an unused bad shade is legal: fall back to exact samples.
    const bool allShades = (deferred || (diamond && area.Width == TerrainDiamondWidth &&
        area.Height == TerrainDiamondRows)) && All_Shades_Fit(draw.shadeTable, draw.paletteSize);
    if (deferred && !allShades) return false;
    bool hasPixels = false;
    for (int y = 0; y < area.Height; ++y) {
        const auto row = rowAt(y);
        if (!row.pixelCount) continue;
        if (diamond && (row.firstColumn >= static_cast<unsigned>(area.Width) ||
            row.pixelCount > static_cast<unsigned>(area.Width) - row.firstColumn ||
            row.sourceOffset >= TerrainDiamondBytes || row.pixelCount > TerrainDiamondBytes - row.sourceOffset)) {
            return false;
        }
        if (allShades && diamond) {
            hasPixels = true;
            if (!deferred && !Byte_Alpha_Row(Alpha_Row(draw.alpha, draw.alphaStride, y) + row.firstColumn,
                    row.pixelCount)) return false;
            continue;
        }
        auto* alpha = Alpha_Row(draw.alpha, draw.alphaStride, y);
        const auto* pixels = draw.indices + static_cast<std::size_t>(y) * imageStride;
        for (unsigned x = row.firstColumn; x < row.firstColumn + row.pixelCount; ++x) {
            if (!diamond && !pixels[x]) continue;
            hasPixels = true;
            if (deferred) break;
            const unsigned a = *Blit_Wrap_A_Buffer(alpha + x);
            if (a >= 256 || (draw.shadeTable[a] | 255) >= draw.paletteSize) return false;
        }
    }
    // A clipped corner can intersect the TMP rectangle without touching
    // the diamond. No color, depth or lighting work is required in that case.
    if (!hasPixels) {
        Trace_Gpu_Path("terrain_skip", diamond ? "empty_corner" : "transparent");
        return true;
    }

    BatchAppend append;
    try {
        // Only split art needs storage. The bit stream travels in the same
        // snapshot as the source indices, including replay and retained pans.
        const auto water = draw.water ? draw.water->kind : TileWaterMask::Automatic;
        unsigned firstBit = SpriteRasterRow::FlatDepth;
        if (water == TileWaterMask::Mixed) {
            constexpr unsigned maskBytes = ((TerrainDiamondBytes + 31) / 32) * sizeof(unsigned);
            const auto& words = draw.water->words;
            const auto needed = diamond ? TerrainDiamondBytes : std::uint64_t(draw.waterStart) +
                std::uint64_t(area.Height - 1) * imageStride + area.Width;
            if (needed > words.size() * 32ull || batch.bytes.size() + words.size() > (1u << 26))
                return false;
            const unsigned offset = diamond ? Store_Diamond_Plane<maskBytes>(words.data()) :
                Store_Bytes(words.data(), unsigned(words.size() * sizeof(unsigned)));
            firstBit = offset * 8 + (diamond ? 0 : draw.waterStart);
        }
        const unsigned diamondIndices = diamond ? Store_Diamond(draw.indices) : 0;
        const unsigned diamondDepth = diamond && draw.zShape ? Store_Diamond(draw.zShape) : SpriteRasterRow::FlatDepth;
        unsigned first = append.firstRow;
        // Never let a transient foreground draw refer back to the saved
        // background rows. Begin_Terrain_Frame retires that suffix by row.
        if (diamond && !batch.terrain.tile && draw.dest == TileSurface &&
            area.Width == TerrainDiamondWidth && area.Height == TerrainDiamondRows) {
            static thread_local unsigned hints[4096]{};
            auto& hint = hints[((diamondIndices ^ (diamondDepth * 31u)) * 2654435769u) >> 20];
            if (Same_Diamond_Rows(hint - 1, *diamond, diamondIndices, diamondDepth, firstBit)) first = hint - 1;
            else hint = first + 1;
        }
        if (first == append.firstRow) {
            for (int y = 0; y < area.Height; ++y) {
                const auto row = rowAt(y);
                const auto rowOffset = static_cast<std::size_t>(y) * imageStride;
                const auto indices = diamond ? diamondIndices + row.sourceOffset
                    : Store_Bytes(draw.indices + rowOffset, row.pixelCount);
                unsigned depth = SpriteRasterRow::FlatDepth;
                if (draw.zShape) {
                    depth = diamond ? diamondDepth + row.sourceOffset : Store_Bytes(draw.zShape + rowOffset, row.pixelCount);
                }
                batch.rows.push_back({indices, row.pixelCount, depth, 0, 0, row.firstColumn, row.pixelCount});
                if (water == TileWaterMask::Mixed)
                    batch.rows.back().Bind_Water(firstBit + (diamond ? row.sourceOffset : unsigned(rowOffset)));
            }
        }
        const unsigned shade = Store_Table(draw.shadeTable, 256, SceneColors888::Role::Shades);
        const unsigned palette = Store_Table(draw.palette, draw.paletteSize);
        const auto mode = diamond ? (draw.zShape ? SceneRasterMode::TerrainDepth : SceneRasterMode::Terrain)
            : (draw.zShape ? SceneRasterMode::TerrainExtraDepth : SceneRasterMode::TerrainExtra);
        SpriteRasterCommand command{area.X, area.Y, area.Width, area.Height,
            first, shade, palette, draw.baseZ, SpriteRasterCommand::Tile_Material(draw.tileType, water),
            mode, draw.zShape ? 1u : 0u};
        if (diamond) command.lightOffset = SpriteRasterCommand::Tile_Geometry(draw.level, draw.ramp);
        batch.Queue({command, {draw.dest, draw.destPixels, draw.zShape ? draw.depth : nullptr,
            draw.alpha, draw.pitch, draw.depthStride, draw.alphaStride}});
        append.committed = true;
        return true;
    } catch (const std::bad_alloc&) {
        return false;
    }
}

bool Try_Queue_Terrain(const TerrainDraw& draw, const TerrainDiamond& diamond)
{
    const auto& bounds = diamond.bounds;
    const bool queued = bounds.height <= TerrainDiamondRows &&
        Queue_Terrain(draw, {bounds.x, bounds.y, bounds.width, bounds.height}, &diamond, 0);
    if (!queued) {
        FrameCost::Add(FrameCost::TerrainCpu);
        Trace_Gpu_Path("terrain_cpu", "diamond", 1);
    }
    return queued;
}

bool Try_Queue_Terrain_Extra(const TerrainDraw& draw, const Rect& bounds, int imageStride)
{
    const bool queued = imageStride >= bounds.Width && Queue_Terrain(draw, bounds, nullptr, imageStride);
    if (!queued) {
        FrameCost::Add(FrameCost::TerrainCpu);
        Trace_Gpu_Path("terrain_cpu", "extra", 1);
    }
    return queued;
}

// Does a byte interval intersect a written span through this row? At
// most the start row and the next row need testing, even across padding.
// Once a header is writable the next row no longer has a fixed address.
// Check every distinct reachable header before accepting the asynchronous
// draw. The two common outcomes need just two comparisons. Wider forks
// deduplicate the extra addresses with one bit per possible byte and clear
// those bits during consumption. No path tree or repeated row scan.

// Bound validation independently of path count and capture only the used
// prefix of the resolved input, once. The GPU follows exactly one cursor.
// Failure leaves Blit responsible for its synchronous partial-write result.
static unsigned Capture_RLE_Headers(const SpriteDraw& submission, const unsigned char* source,
    std::size_t available, std::size_t capacity, int first, unsigned limit)
{
    const auto& [draw, input, output] = submission;
    if (Is_Warp(draw.mode)) return 0;
    const auto* target = reinterpret_cast<const unsigned char*>(output.destPixels);
    const auto start = source - target;
    const auto bound = (std::min)(available, std::size_t(OrderedRleCrop::StreamWords) * 4);
    const bool shadow = draw.mode == SceneRasterMode::ShadowSprite;
    constexpr unsigned unknown = 256;
    std::vector<unsigned short> indices;
    if (!shadow) indices.reserve(draw.height - first);
    RleHeaders current, next;
    current.Add(0);
    unsigned extent = 0, budget = SpriteRasterCommand::OrderedByteLimit;
    for (int row = first; row < draw.height; ++row) {
        const bool last = row + 1 == draw.height;
        unsigned common = unknown;
        for (unsigned h = 0; h < current.count; ++h) {
            const unsigned at = h < 2 ? current.local[h] : current.extra[h - 2];
            if (at / 64 < current.bits.size()) current.bits[at / 64] &= ~(1ull << (at % 64));
            if (!budget || std::size_t(at) + 2 + limit > bound) return 0;
            --budget;
            extent = (std::max)(extent, at + 2 + limit);
            const unsigned length = source[at] | (unsigned(source[at + 1]) << 8);
            if (length < 3) return 0;
            const auto address = start + at;
            const auto enqueue = [&](unsigned jump) {
                // fits() checks an earlier writer's result before Blit.
                // A same-row replacement is only a displacement afterwards.
                if (!jump || (jump < 3 && address < std::ptrdiff_t(row) * draw.pitch)
                    || jump > capacity - at) return false;
                if (!last) {
                    if (std::size_t(at) + jump + 2 + limit > bound) return false;
                    next.Add(at + jump);
                }
                return true;
            };
            if (!enqueue(length)) return 0;
            // Only a literal first index can prove a palette result without
            // decoding the row. Record agreement at joins for later writers.
            const unsigned index = shadow || draw.leadSkip ||
                (row && draw.HitsWrite(address + 2, 1, row - 1)) ? unknown : source[at + 2];
            if (!h) common = index;
            else if (common != index) common = unknown;
            if (!draw.HitsWrite(address, 2, row)
                || (last && address >= std::ptrdiff_t(row) * draw.pitch)) continue;

            if (address & 1) {
                if (!shadow) return 0;
                // An odd word straddles two independent 565 stores. Each
                // byte can be retained or darkened by its own depth test.
                unsigned both = length;
                for (unsigned n = 0; n != 2; ++n) {
                    const auto byte = address + n;
                    if (!draw.HitsWrite(byte, 1, row)) continue;
                    const auto aligned = byte & ~std::ptrdiff_t(1);
                    const auto* p = target + aligned;
                    // An odd header may start in the high byte of the
                    // preceding packed pixel, still in the resolved prefix.
                    if (p + 2 > source + available) return 0;
                    const unsigned color = ((p[0] | (unsigned(p[1]) << 8)) >> 1) & draw.tint;
                    const unsigned mask = 255u << (8 * n);
                    const unsigned part = (color >> (8 * (byte & 1)) & 255u) << (8 * n);
                    if (!enqueue((length & ~mask) | part)) return 0;
                    both = (both & ~mask) | part;
                }
                if (!enqueue(both)) return 0;
                continue;
            }
            if (shadow) {
                if (!enqueue((length >> 1) & draw.tint)) return 0;
                continue;
            }
            const int writer = int(address / draw.pitch);
            const int column = int(address % draw.pitch) / 2;
            unsigned literal = unknown;
            if (!column && !draw.leadSkip) {
                if (writer < first) {
                    const auto& prior = batch.rows[batch.rows.size() - first + writer];
                    if (!prior.pixelCount)
                        literal = reinterpret_cast<const unsigned char*>(batch.bytes.data())[prior.rleOffset];
                } else literal = writer == row ? index : indices[writer - first];
            }
            if (!literal) continue;
            unsigned shade = 0;
            if (!draw.unlitBlend) {
                if (Shroud_Deferred()) return 0;
                const auto alpha = *Blit_Wrap_A_Buffer(Alpha_Row(output.alpha, draw.alphaStride, writer) + column);
                if (alpha >= 256) return 0;
                shade = input.shadeTable[alpha];
            }
            const auto check = [&](unsigned value) {
                const unsigned entry = shade | value;
                if (entry >= unsigned(draw.paletteSize)) return false;
                const unsigned color = input.palette[entry];
                if (!Is_Blend(draw.mode)) return enqueue(color | draw.tint);
                return enqueue(Blend565(draw.mode, draw.tint)(color, length));
            };
            if (literal != unknown) {
                if (!check(literal)) return 0;
            } else {
                // An interior index would require simulating earlier runs
                // and Z tests. Prove all opaque palette outcomes instead,
                // charging the same finite budget as reachable headers.
                if (budget < 255) return 0;
                budget -= 255;
                for (unsigned value = 1; value < 256; ++value)
                    if (!check(value)) return 0;
            }
        }
        if (!shadow) indices.push_back(static_cast<unsigned short>(common));
        current.count = 0;
        current.extra.clear();
        std::swap(current, next);
    }
    return extent;
}

static bool Capture_Shared_Row(const SpriteDraw& submission, const unsigned char* source, int row,
    std::size_t available, std::size_t capacity, SpriteRasterRow& data, SpriteRasterRow& stream)
{
    const auto& [draw, input, output] = submission;
    const auto start = source - reinterpret_cast<const unsigned char*>(output.destPixels);
    const auto length = data.rleSize + 2;
    if (length > capacity || (row + 1 < draw.height && length > available)) return false;
    // A nonempty SHP run costs at most two bytes per source pixel.
    const auto limit = 2 * (std::size_t(draw.leadSkip) + draw.width);
    if (draw.HitsWrite(start, 2, row)
        && (row + 1 < draw.height || start < std::ptrdiff_t(row) * draw.pitch)) {
        if (limit > SpriteRasterCommand::OrderedByteLimit) return false;
        data.firstColumn = Capture_RLE_Headers(submission, source, available, capacity, row, unsigned(limit));
        if (!data.firstColumn) return false;
        data.rleOffset = Store_Bytes(source, data.firstColumn);
        data.rleSize = unsigned(limit);
        data.Bind_Live_Bytes(unsigned(start));
        stream = data;
        return true;
    }
    const bool live = draw.HitsWrite(start + 2, data.rleSize, row);
    if (live || length > available) {
        if (limit > available - 2 || limit > SpriteRasterCommand::OrderedByteLimit) return false;
        data.rleSize = unsigned(limit);
        if (live) data.Bind_Live_Bytes(unsigned(start + 2));
    }
    return true;
}

// No entry point here accepts source pixels, temporary depth art or palette
// addresses. Replay retains only the target bindings and owned batch offsets.
static PendingDraw Bind_Pending(const SpriteRasterCommand& command, const ECS::SpriteView& draw,
    const SpriteTarget& output)
{
    PendingDraw pending{command, {output.dest, output.destPixels, output.depth, output.alpha,
        draw.pitch, draw.depthStride, draw.alphaStride}};
    pending.selection.phase = draw.depth.motionPhase;
    return pending;
}

// Both live and prepared layouts own the same compact visible plane.
// Strided inputs are copied during the required row walk instead.
static bool Begin_Sprite_Plane(const SpriteDraw& submission, ECS::SpritePlane plane, unsigned& offset)
{
    if (plane.kind == ECS::SpritePlane::Kind::None) return true;
    std::size_t endWords;
    if (!plane.Reserve(batch.bytes.size(), offset, endWords)) return false;
    batch.bytes.resize(endWords);
    if (plane.stride == submission.view.width) {
        const auto& input = submission.input;
        const void* pixels = plane.kind == ECS::SpritePlane::Kind::Depth ?
            static_cast<const void*>(input.zShape) : input.encoded;
        std::memcpy(reinterpret_cast<unsigned char*>(batch.bytes.data()) + offset, pixels, plane.bytes);
    }
    return true;
}

// The general capture path also supports aliased streams, Z images,
// partial index rows, shadow lift, warp sampling and ordered replay.
template<bool shared>
static bool Record_Sprite_Rows(const SpriteDraw& submission, std::size_t available,
    bool sharedDepth, std::size_t capacity, unsigned& depthOrigin, bool& ordered)
{
    const auto& [draw, input, output] = submission;
    auto* source = input.encoded;
    const bool sharedSource = available != 0;
    const auto* target = reinterpret_cast<const unsigned char*>(output.destPixels);
    SpriteRasterRow stream{};
    auto depth = draw.depth;
    // Snapshot the clipped index or depth plane once. Rows have byte offsets,
    // so only the end of the block needs padding. Aliased RLE must still
    // capture its depth in order with each source row.
    const auto plane = draw.Plane(shared, input.zShape != nullptr);
    const bool packDepth = plane.kind == ECS::SpritePlane::Kind::Depth;
    const unsigned char* lift=nullptr;
    if (draw.indexStride && draw.mode==SceneRasterMode::ShadowSprite && shadowReceiver.lift) {
        const auto start=reinterpret_cast<std::uintptr_t>(source)-reinterpret_cast<std::uintptr_t>(shadowReceiver.coverage);
        if (start<shadowReceiver.size && std::size_t(draw.height-1)*draw.indexStride+draw.width<=shadowReceiver.size-start)
            lift=shadowReceiver.lift+start;
    }
    unsigned planeOffset = 0;
    if (!Begin_Sprite_Plane(submission, plane, planeOffset)) return false;
    for (int row = 0; row < draw.height; ++row) {
        if (draw.indexStride) {
            const auto width = static_cast<unsigned>(draw.width);
            if (draw.indexStride != draw.width)
                std::memcpy(reinterpret_cast<unsigned char*>(batch.bytes.data()) + planeOffset,
                    source + std::size_t(row) * draw.indexStride, width);
            const unsigned liftOffset=lift ? Store_Bytes(lift+std::size_t(row)*draw.indexStride,width) : SpriteRasterRow::FlatDepth;
            batch.rows.push_back({planeOffset, width, liftOffset, depth.z, 0, 0,
                draw.mode == SceneRasterMode::IndexedSprite ? 0u : width});
            planeOffset += width;
            depth.Advance();
            continue;
        }
        auto data = stream;
        if (!stream.firstColumn) {
            const auto offset = std::size_t(source - input.encoded);
            if constexpr (shared) {
                if (sharedSource && offset + 2 > available) return false;
            }
            const unsigned length = source[0] | (unsigned(source[1]) << 8);
            if (length < 3) return false;
            data.rleSize = length - 2;
            data.firstColumn = draw.WarpPhase(row);
            if constexpr (shared) {
                if (sharedSource) {
                    if (!Capture_Shared_Row(submission, source, row, available - offset, capacity - offset,
                            data, stream)) return false;
                    ordered |= data.pixelCount != 0;
                }
            }
            if (!stream.firstColumn) data.rleOffset = Store_Bytes(source + 2, data.rleSize);
            source += length;
        }
        if constexpr (shared) {
            if (sharedDepth && !depthOrigin) {
                const auto start = reinterpret_cast<const unsigned char*>(input.zShape) - target;
                if (draw.HitsWrite(start + std::ptrdiff_t(row) * draw.zStride, draw.width, row)) {
                    depthOrigin = SpriteRasterCommand::AliasOrigin + unsigned(start);
                    ordered = true;
                }
            }
        }
        if (packDepth) {
            // Storing the RLE row can reallocate the stream. Reacquire its base.
            if (draw.zStride != draw.width)
                std::memcpy(reinterpret_cast<unsigned char*>(batch.bytes.data()) + planeOffset,
                    input.zShape + std::size_t(row) * draw.zStride, draw.width);
            data.depthOffset = planeOffset;
            planeOffset += draw.width;
        } else {
            data.depthOffset = input.zShape ? Store_Bytes(input.zShape + row * draw.zStride, draw.width)
                                          : SpriteRasterRow::FlatDepth;
        }
        data.baseZ = depth.z;
        data.leadSkip = draw.leadSkip;
        batch.rows.push_back(data);
        if (!input.zShape) depth.Advance();
    }
    return true;
}

static const ActorRows::Program* Prepared_Actor_Shape(const SpriteDraw& submission) noexcept
{
    if (!actorCommands || !batch.frameActive) return nullptr;
    const auto* actor = ECS::activeActorDraw;
    if (!actor) {
        // Static building art and its last-seen silhouette belong to the
        // retained ground stream. Share only the geometry of an independent
        // depth plane. Never synthesize a foreground identity for either.
        if (submission.target.dest != TileSurface || !submission.input.zShape) return nullptr;
        return actorCommands->Shape(batch.capture, submission.view, true);
    }
    // A normal animation issues its stock ground cast in the animation
    // pass; the separate Shadow pass is used by TechnoClass. Keep live
    // visibility, translucency and emission decisions in the respective draw.
    switch (actor->pass) {
    case ECS::ActorPass::Body:
    case ECS::ActorPass::Payload:
    case ECS::ActorPass::Projectile:
        if (submission.view.Shadow() || Is_Blend(submission.view.mode)) return nullptr;
        break;
    case ECS::ActorPass::Shadow:
        if (!submission.view.Shadow()) return nullptr;
        break;
    case ECS::ActorPass::Animation:
    case ECS::ActorPass::Particle:
        break;
    default:
        return nullptr;
    }
    return actorCommands->Shape(batch.capture, submission.view, submission.input.zShape != nullptr);
}

// Only the layout crossed the handoff. A new SHP frame of identical size
// may have different row lengths, indices and colors. Bind those bytes NOW,
// including any intervening two-byte headers, in one owned contiguous copy.
// The outer BatchAppend rolls back even a malformed final row.
static bool Bind_Actor_Rows(const ActorRows::Program& plan, const SpriteDraw& submission, unsigned& copied)
{
    const auto& key = plan.geometry;
    const auto& draw = submission.view;
    const auto* source = submission.input.encoded;
    const auto plane = draw.Plane(false, key.depthPlane);
    unsigned planeOffset = 0;
    if (!Begin_Sprite_Plane(submission, plane, planeOffset)) return false;
    const bool raw = key.Raw();
    const bool strided = plane.bytes && plane.stride != key.width;
    const auto* samples = raw ? source : reinterpret_cast<const unsigned char*>(submission.input.zShape);
    // Neither pushing rows nor reading the source can move the byte block.
    // Do not retain its address over Store_Bytes, which can grow the stream.
    auto* packed = strided ? reinterpret_cast<unsigned char*>(batch.bytes.data()) + planeOffset : nullptr;
    if (!raw && batch.bytes.size() > (UINT_MAX - unsigned(key.height) * 65535u) / 4u) return false;
    const auto base = unsigned(batch.bytes.size()) * 4u;
    unsigned used = 0;
    for (int i = 0; i < key.height; ++i) {
        auto row = plan.rows[i];
        row.baseZ += draw.depth.z;
        if (strided) {
            std::memcpy(packed, samples + std::size_t(i) * plane.stride, key.width);
            packed += key.width;
        }
        if (raw) {
            row.rleOffset += planeOffset;
        } else {
            const unsigned size = source[used] | (unsigned(source[used + 1]) << 8);
            if (size < 3) return false;
            row.rleOffset = base + used;
            row.rleSize = size - 2;
            used += size;
            if (key.depthPlane) row.depthOffset += planeOffset;
        }
        batch.rows.push_back(row);
    }
    copied = unsigned(plane.bytes);
    // Byte zero in a compact RLE block is the first payload. Later payloads
    // still differ by full row lengths, including the intervening headers.
    if (!raw) {
        Store_Bytes(source + 2, used - 2);
        copied += used - 2;
    }
    return true;
}

template<bool shared>
static bool Queue_Sprite(const SpriteDraw& submission, std::size_t available, bool sharedDepth, std::size_t capacity = 0)
{
    const auto& [draw, input, output] = submission;
    if (!input.encoded || !Can_Queue(submission)) return false;
    BatchAppend append;
    try {
        unsigned depthOrigin = 0, copied = 0;
        bool ordered = false;
        const ActorRows::Program* plan = nullptr;
        if constexpr (!shared) {
            if (collectingActorCommands) plan = Prepared_Actor_Shape(submission);
        }
        if (plan) {
            if (!Bind_Actor_Rows(*plan, submission, copied)) return false;
        } else if (!Record_Sprite_Rows<shared>(submission, available, sharedDepth, capacity, depthOrigin, ordered))
            return false;
        unsigned shade = 0;
        unsigned palette = 0;
        if (draw.mode != SceneRasterMode::ShadowSprite) {
            if (draw.unlitBlend) shade = SpriteRasterCommand::NoShade;
            else if (!Is_Unlit_Warp(draw.mode)) shade = Store_Table(input.shadeTable, 256, SceneColors888::Role::Shades);
            palette = Store_Table(input.palette, draw.paletteSize);
        }
        auto command = plan ? plan->command : SpriteRasterCommand{0, 0, draw.width, draw.height,
            0, 0, 0, 0, 0, draw.mode, unsigned(draw.depthWrite)};
        command.x = draw.x;
        command.y = draw.y;
        command.firstRow = append.firstRow;
        command.shadeOffset = shade;
        command.paletteOffset = palette;
        command.baseZ = draw.depth.z;
        command.tint = draw.tint;
        const auto* rgb=SpriteRGB::current;
        const auto* color=draw.mode==SceneRasterMode::IndexedSprite && !ordered && draw.indexStride && rgb
            ? rgb->Match(input.encoded,draw.indexStride,draw.width,draw.height) : nullptr;
        if (color) {
            const size_t rowWords=size_t(draw.width)*rgb->words;
            const size_t start=batch.bytes.size(), count=rowWords*draw.height;
            if (start+count>UINT_MAX/4) return false;
            batch.bytes.resize(start+count);
            auto* dst=batch.bytes.data()+start;
            if (draw.width==draw.indexStride) std::memcpy(dst,color,count*sizeof(unsigned));
            else for (int y=0;y<draw.height;++y)
                std::memcpy(dst+y*rowWords,color+y*draw.indexStride*rgb->words,rowWords*sizeof(unsigned));
            command.lightOffset=unsigned(start*4);
            command.lightStride=SpriteRasterCommand::RgbPlane | (rgb->neutral<<20) |
                (rgb->level<<12) | unsigned(rowWords*4);
            if (rgb->words==2) command.lightStride|=SpriteRasterCommand::RgbEmission;
        } else if ((facade.map || facade.samples) && !ordered && (draw.mode==SceneRasterMode::LitSprite ||
            draw.mode==SceneRasterMode::IndexedSprite)) Bind_Facade(command);
        else if (bridgeMarker && !ordered && (draw.mode == SceneRasterMode::LitSprite ||
            draw.mode == SceneRasterMode::IndexedSprite)) command.lightOffset = bridgeMarker;
        if (draw.mode == SceneRasterMode::ShadowSprite && draw.indexStride)
            command.tint |= dynamicShadowOpacity << 16;
        if (!command.Has_Emission_RGB() && bloomEmission > 0 && (draw.mode == SceneRasterMode::LitSprite ||
            draw.mode == SceneRasterMode::IndexedSprite || Is_Blend(draw.mode)))
            command.emissionPaletteOffset = Store_Table(bloomPalette ? bloomPalette :
                input.palette + ((draw.paletteSize / 256 - 1) / 2) * 256, 256, SceneColors888::Role::Emission) |
                (bloomBuilding ? SpriteRasterCommand::BuildingEmission : 0u);
        if constexpr (shared) {
            if (ordered) {
                command.Bind_Ordered_RLE(unsigned(draw.pitch), depthOrigin);
            }
        }
        batch.Queue(Bind_Pending(command, draw, output));
        append.committed = true;
        if (plan) {
            if (draw.Shadow()) ++actorCommandTotals.shadows;
            else if (Is_Blend(draw.mode)) ++actorCommandTotals.blends;
            else if (plan->geometry.Raw()) ++actorCommandTotals.raw;
            else ++actorCommandTotals.rle;
            if (plan->geometry.depthPlane) ++actorCommandTotals.depthPlanes;
            actorCommandTotals.boundRows += draw.height;
            actorCommandTotals.bytes += copied;
        }
        if (draw.mode == SceneRasterMode::IndexedSprite && draw.depthWrite)
            FrameCost::Add(FrameCost::IndexedDepthQueued);
        return true;
    } catch (const std::bad_alloc&) {
        return false;
    }
}

bool Try_Queue_Sprite(const SpriteDraw& submission)
{
    return Queue_Sprite<false>(submission, 0, false);
}

// The first stamp is authoritative, including its freshly copied rows and
// palette. Only its *offsets* are shared. Each further command still has its
// own target, alpha/depth ring locations and native actor/pass attribution.
int Queue_Marker_Run(const SpriteDraw& first, ECS::MarkerRun run)
{
    if (!Try_Queue_Sprite(first)) return 0;
    if (run.count < 2 || run.count > ECS::MarkerRun::Limit ||
        !collectingActorCommands || !actorCommands || !batch.frameActive ||
        !ECS::activeActorDraw || ECS::activeActorDraw->pass != ECS::ActorPass::Status ||
        facade.map || facade.samples || bridgeMarker || bloomEmission != 0 ||
        first.view.depth.z != -1 || first.view.depthWrite || first.view.leadSkip ||
        first.input.zShape || first.view.tint || (first.view.pitch & 1)) return 1;
    const auto tail = actorCommands->Tail(batch.capture, run, first.view);
    if (tail.empty()) return 1;
    const auto stamp = batch.pending.back().command;
    const auto& zb = DepthBuffer->Get_Bounds();
    const auto& ab = AlphaBuffer->Get_Bounds();
    int queued = 1;
    SpriteDraw live = first;
    try {
        // The caller proved the whole span fits the current clip, backing
        // surface and planes. Can_Queue still checks each live alpha row.
        for (auto command : tail) {
            const auto offset = std::ptrdiff_t(command.y) * (first.view.pitch / 2) + command.x;
            live.view.x = command.x += first.view.x;
            live.view.y = command.y += first.view.y;
            live.target.destPixels = first.target.destPixels + offset;
            live.target.depth = reinterpret_cast<unsigned short*>(DepthBuffer->Get_Buffer_Offset(
                {command.x, command.y - zb.Y}));
            live.target.alpha = reinterpret_cast<unsigned short*>(Shroud_Offset(*AlphaBuffer,
                {command.x, command.y - ab.Y}, command.width, command.height, true));
            if (!Can_Queue(live)) break;
            command.firstRow = stamp.firstRow;
            command.shadeOffset = stamp.shadeOffset;
            command.paletteOffset = stamp.paletteOffset;
            batch.Queue(Bind_Pending(command, live.view, live.target));
            ++queued;
        }
    } catch (const std::bad_alloc&) {
        // Already appended stamps stay valid. The caller resumes at queued.
    }
    auto& accepted = run.diagonal ? markerCommandTotals.diagonal : markerCommandTotals.horizontal;
    accepted += queued - 1;
    markerCommandTotals.reused += std::uint64_t(queued - 1) * stamp.height;
    markerCommandTotals.partial += queued < run.count;
    return queued;
}

bool Try_Queue_Shared_RLE(const SpriteDraw& submission, std::size_t available, bool sharedDepth, std::size_t capacity)
{
    const auto& [draw, input, output] = submission;
    constexpr int maxSide = D3D11_REQ_TEXTURE2D_U_OR_V_DIMENSION;
    // Standard rows fit in the resolved prefix. A padded or redirected
    // stream can safely extend past it on an already materialized world
    // surface. Never resolve another command or copy a whole surface here.
    if (available && available < capacity && batch.pending.empty() && !batch.base.deferred
        && (output.dest == TileSurface || output.dest == CompositeSurface) && output.dest != VisibleSurface
        && output.dest != SidebarSurface && output.dest != radarSource.surface
        && (!sidebarPips || output.dest != sidebarPips->target)) available = capacity;
    return !draw.indexStride && draw.mode != SceneRasterMode::IndexedSprite && draw.pitch > 0 && draw.pitch <= 2 * maxSide
        && draw.height <= maxSide && (available || sharedDepth)
        && (!sharedDepth || (input.zShape && draw.zStride * 2LL == draw.pitch))
        && available <= capacity && Queue_Sprite<true>(submission, available, sharedDepth, capacity);
}

static bool Can_Queue_Primitive(const Surface* dest)
{
    return batch.frameActive && !batch.capturing && Sprites_Enabled() && dest && dest == CompositeSurface &&
        dest->Bytes_Per_Pixel() == 2 && dest->Can_Lock() && DepthBuffer && AlphaBuffer;
}

static bool Glyph_Target_Ready(const Surface* dest)
{
    if (dest && dest == SidebarSurface && SidebarPanelScope::current)
        return batch.frameActive && !batch.capturing && Sprites_Enabled() && !dest->Is_Direct_Draw() &&
            dest->Bytes_Per_Pixel() == 2 && dest->Can_Lock() && DepthBuffer && AlphaBuffer;
    return Can_Queue_Primitive(dest);
}

bool Can_Queue_Glyphs(const Surface* dest)
{
    // BitFont checks here before borrowing a lock. A pre-existing sidebar
    // pointer promises immediate writes. The glyph submission below runs
    // inside the font's own lock and must still recheck frame eligibility.
    return Glyph_Target_Ready(dest) && (dest != SidebarSurface || !dest->Is_Locked());
}

static thread_local const Surface* primitiveTarget = nullptr;

PrimitiveBatchScope::PrimitiveBatchScope(const Surface* target) : previous(primitiveTarget)
{
    primitiveTarget = target;
}

PrimitiveBatchScope::~PrimitiveBatchScope()
{
    primitiveTarget = previous;
}

bool PrimitiveBatchScope::Covers(const Surface* target)
{
    return target == primitiveTarget;
}

void Append_Solid(Surface& dest, const Rect& bounds, unsigned short color, unsigned mix = 0)
{
    // All rows of a constant color share one empty descriptor.
    const auto first = static_cast<unsigned>(batch.rows.size());
    batch.rows.push_back({0, 0, SpriteRasterRow::FlatDepth});
    const SpriteRasterCommand command{bounds.X, bounds.Y, bounds.Width, bounds.Height,
        first, mix, 0, 0, color, SceneRasterMode::Solid, 0};
    batch.Queue({command, {&dest}});
}

static bool Queue_Fill(Surface& dest, const Rect& bounds, unsigned short color, unsigned mix)
{
    if (!Can_Queue_Primitive(&dest) || bounds.X < 0 || bounds.Y < 0 || !bounds.Is_Valid() ||
        bounds.Width > dest.Get_Width() - bounds.X || bounds.Height > dest.Get_Height() - bounds.Y) return false;
    BatchAppend append;
    try {
        Append_Solid(dest, bounds, color, mix);
        append.committed = true;
    } catch (const std::bad_alloc&) {
        return false;
    }
    return true;
}

bool Try_Queue_Fill(Surface& dest, const Rect& bounds, unsigned short color)
{
    if (&dest == SidebarSurface && SidebarPanelScope::current && Can_Queue_Sidebar(dest) &&
        dest.Bytes_Per_Pixel() == 2 && Contains(dest.Get_Rect(), bounds))
        return Queue_Panel_Draw(dest, {bounds, nullptr, nullptr, 0, 0, 0, SceneRasterMode::Solid, color});
    return Queue_Fill(dest, bounds, color, 0);
}

bool Try_Queue_Blended_Fill(Surface& dest, const Rect& bounds, unsigned short color, unsigned opacity)
{
    return Queue_Fill(dest, bounds, color, 1 + (std::min)(opacity, 100u) * 255 / 100);
}

#include "game/gpu_surface_write.inl"

static bool Queue_Integer_Line(bool masked, Surface& dest, const Point2D& start, const Point2D& end, unsigned short color,
    bool drawOnZeroAlpha, const bool* pattern, int phase, int direction)
{
    if (!Can_Queue_Primitive(&dest) || start.X < 0 || start.X > end.X || end.X >= dest.Get_Width() ||
        start.Y < 0 || end.Y < 0 || start.Y >= dest.Get_Height() || end.Y >= dest.Get_Height()) return false;
    const int dx = end.X - start.X;
    const int dy = std::abs(end.Y - start.Y);
    const bool up = end.Y < start.Y;
    const bool steep = dy >= dx;
    const int major = steep ? dy : dx;
    const int minor = steep ? dx : dy;
    const int steps = major + (minor == 0);
    if (major >= D3D11_REQ_TEXTURE2D_U_OR_V_DIMENSION) return false;
    if (masked) {
        // DSurface indexes the ring by absolute X and Y relative to the viewport.
        const auto& a = AlphaBuffer->Get_Bounds();
        const auto& z = DepthBuffer->Get_Bounds();
        const Rect bounds(start.X, up ? end.Y : start.Y, dx + 1, dy + 1);
        if (!Contains(a, bounds) || end.X >= a.Width || !Contains({0, z.Y, z.Width, z.Height}, bounds) ||
            a.Width != AlphaBuffer->Get_Buffer_Width()) return false;
    }

    unsigned dashes = 0xffffu;
    if (pattern) {
        // Decode at most one period of the caller's borrowed array. Even an
        // empty period consumes every step for the caller's return phase.
        dashes = 0;
        for (int i = 0; i < (std::min)(steps, 16); ++i) {
            if (pattern[(phase + i * direction) & 15]) dashes |= 1u << i;
        }
        if (!dashes) return true;
    }
    const unsigned flags = (steep ? MaskedLineFlags::Steep : 0u) | (up ? MaskedLineFlags::Up : 0u) |
        (drawOnZeroAlpha ? MaskedLineFlags::OnZero : 0u);
    const int divisor = (std::max)(major, 1);
    const int bias = (divisor - 1) / 2; // Strict delta > 0 in DSurface, ties round down.
    BatchAppend append;
    const auto pendingBefore = batch.pending.size();
    try {
        if (!masked && !minor && dashes == 0xffffu) {
            Append_Solid(dest, {start.X, up ? end.Y : start.Y, dx + 1, dy + 1}, color);
            append.committed = true;
            return true;
        }
        batch.rows.push_back({0, 0, SpriteRasterRow::FlatDepth, 0, 0, unsigned(minor), unsigned(divisor)});
        // One command per axis line. Split diagonals every two periods so
        // binning and local replay stay linear, without CPU pixel masks.
        const int block = minor ? 32 : steps;
        for (int first = 0; first < steps; first += block) {
            const int count = (std::min)(block, steps - first);
            const int numerator = first * minor + bias;
            const int low = numerator / divisor;
            const int high = (numerator + (count - 1) * minor) / divisor;
            const int x = start.X + (steep ? low : first);
            const int y = up ? start.Y - (steep ? first + count - 1 : high) : start.Y + (steep ? first : low);
            const int width = steep ? high - low + 1 : count;
            const int height = steep ? count : high - low + 1;
            const SpriteRasterCommand command{x, y, width, height, append.firstRow, dashes, flags,
                numerator - low * divisor, color, masked ? SceneRasterMode::MaskedLine : SceneRasterMode::ParametricLine, 0};
            batch.Queue({command, {&dest}});
        }
        append.committed = true;
        return true;
    } catch (const std::bad_alloc&) {
        batch.pending.resize(pendingBefore);
        return false;
    }
}

bool Try_Queue_Line(Surface& dest, const Point2D& start, const Point2D& end, unsigned short color,
    const bool* pattern, int phase, int direction)
{
    if (&dest == SidebarSurface && SidebarPanelScope::current && !pattern && Can_Queue_Sidebar(dest) &&
        (start.X == end.X || start.Y == end.Y)) {
        const Rect edge(start.X, (std::min)(start.Y, end.Y), end.X - start.X + 1, std::abs(end.Y - start.Y) + 1);
        return Contains(dest.Get_Rect(), edge) && Queue_Panel_Draw(dest,
            {edge, nullptr, nullptr, 0, 0, 0, SceneRasterMode::Solid, color});
    }
    return Queue_Integer_Line(false, dest, start, end, color, false, pattern, phase, direction);
}

bool Try_Queue_Masked_Line(Surface& dest, const Point2D& start, const Point2D& end, unsigned short color,
    bool drawOnZeroAlpha, const bool* pattern, int phase, int direction)
{
    return Queue_Integer_Line(true, dest, start, end, color, drawOnZeroAlpha, pattern, phase, direction);
}

void Draw_Laser(Surface& dest, const Rect& clip, Point2D start, Point2D end, int startZ, int endZ,
    int thickness, unsigned inner, unsigned outer, float intensity)
{
    if (!DepthBuffer || !AlphaBuffer || dest.Bytes_Per_Pixel() != 2 || !(intensity > 0) ||
        std::abs(1LL*endZ - startZ) > 65535) return;
    const auto& zb = DepthBuffer->Get_Bounds();
    const auto& ab = AlphaBuffer->Get_Bounds();
    const Rect view = Intersect(Intersect(dest.Get_Rect(), clip), Intersect(
        Rect(0, zb.Y, zb.Width, zb.Height), Rect(0, ab.Y, ab.Width, ab.Height)));
    if (!view.Is_Valid() || zb.Width != DepthBuffer->Get_Buffer_Width() ||
        ab.Width != AlphaBuffer->Get_Buffer_Width()) return;
    const double dx = double(end.X) - start.X, dy = double(end.Y) - start.Y;
    const double length = std::hypot(dx, dy);
    if (!length || std::abs(dx) > 65535 || std::abs(dy) > 65535 ||
        std::abs(1LL*start.X) > 65535 || std::abs(1LL*start.Y) > 65535) return;
    start += clip.Top_Left();
    end += clip.Top_Left();
    const int ux = int(std::lround(dx*8192/length)), uy = int(std::lround(dy*8192/length));
    const unsigned len = unsigned(std::lround((dx*ux + dy*uy)/512));
    const int radius = std::clamp(thickness, 1, MaxLaserRadius);
    const unsigned opacity = unsigned(std::lround((std::min)(intensity, 1.f)*256));
    if (!opacity) return;

    // Clip before subdividing. Disjoint major-axis strips keep long diagonals
    // out of unrelated bins without drawing one parallel line per width step.
    const bool steep = std::abs(dy) > std::abs(dx);
    const int a = steep ? start.Y : start.X, b = steep ? end.Y : end.X;
    const int minor = steep ? start.X : start.Y;
    const double slope = steep ? dx/dy : dy/dx;
    const int pad = radius + (outer ? 2 + (std::min)(7, radius/3) : 0) + 1;
    const int reach = int(std::ceil(pad*length/std::abs(b-a))) + 1;
    const int origin = steep ? view.Y : view.X;
    const int first = (std::max)(origin, (std::min)(a,b)-pad);
    const int past = (std::min)(origin + (steep ? view.Height : view.Width), (std::max)(a,b)+pad+1);
    const int step = (std::max)(32, radius*2);
    const bool defer = Can_Queue_Primitive(&dest) && CompositeSurface->Can_Defer_Primitive() &&
        ab.Width == zb.Width && DSurface::RedRight == 11 && DSurface::GreenRight == 5 && DSurface::BlueRight == 0;
    for (int i = first; i < past; i += step) {
        const int j = (std::min)(i + step, past);
        const int m = minor + int(std::lround((i-a)*slope));
        const int n = minor + int(std::lround((j-1-a)*slope));
        const int low = (std::min)(m,n)-reach, span = std::abs(m-n)+2*reach+1;
        const Rect box = Intersect(view, steep ? Rect(low,i,span,j-i) : Rect(i,low,j-i,span));
        if (!box.Is_Valid()) continue;
        const int z = (unsigned(startZ) + DepthBuffer->Get_Scroll() + zb.Y - box.Y - clip.Y) & 65535u;
        const SpriteRasterRow row{unsigned(start.X-box.X), unsigned(start.Y-box.Y), outer,
            ux, uy, len, unsigned(endZ-startZ)};
        SpriteRasterCommand c{box.X, box.Y, box.Width, box.Height, 0, unsigned(radius), opacity,
            z, inner, SceneRasterMode::Laser, 0};
        if (!Valid_Depth_Line(c, row)) continue;
        auto* depth = reinterpret_cast<unsigned short*>(DepthBuffer->Get_Buffer_Offset({box.X,box.Y-zb.Y}));
        auto* alpha = reinterpret_cast<unsigned short*>(Shroud_Offset(*AlphaBuffer,
            {box.X,box.Y-ab.Y}, box.Width, box.Height, true));
        if (!depth || !alpha) continue;
        if (defer) {
            BatchAppend append;
            try {
                c.firstRow = append.firstRow;
                batch.rows.push_back(row);
                batch.Queue({c, ReplayTarget::Planes(&dest, depth, zb.Width, alpha, ab.Width)});
                append.committed = true;
                continue;
            } catch (const std::bad_alloc&) {
                // Fall through for this strip only. Earlier strips never overlap.
            }
        }
        SpriteAccessScope access(&dest, box);
        Shroud_Read(box);
        auto* pixels = static_cast<unsigned short*>(dest.Lock(box.Top_Left()));
        if (!pixels) continue;
        Replay_Depth_Line(c, row, pixels, dest.Stride()/2,
            [&](int x, int y) -> unsigned short& { return *Blit_Wrap_Z_Buffer(Depth_Row(depth, zb.Width, y)+x); },
            [&](int x, int y) { return *Blit_Wrap_A_Buffer(Alpha_Row(alpha, ab.Width, y)+x); });
        dest.Unlock();
    }
}

bool Try_Queue_Depth_Line(Surface& dest, const Point2D& start, const Point2D& end, int clipY,
    int startDepth, int endDepth, bool writeDepth, SceneRasterMode mode, unsigned tint,
    unsigned parameter, float intensity)
{
    if (mode == SceneRasterMode::Laser || !Is_Depth_Line(mode) || !Can_Queue_Primitive(&dest) || start.X > end.X ||
        DSurface::RedLeft != 3 || DSurface::RedRight != 11 || DSurface::GreenLeft != 2 ||
        DSurface::GreenRight != 5 || DSurface::BlueLeft != 3 || DSurface::BlueRight != 0) return false;

    const int dx = end.X - start.X, dy = std::abs(end.Y - start.Y);
    const bool up = end.Y < start.Y;
    const auto& zb = DepthBuffer->Get_Bounds();
    const auto& ab = AlphaBuffer->Get_Bounds();
    const bool aa = mode == SceneRasterMode::DepthAntialiasLine;
    Rect bounds(start.X, up ? end.Y : start.Y, dx + 1, dy + 1);
    if (aa) {
        if (ab.X < 0 || ab.X > start.X || (!dx && !dy) || parameter > 7 ||
            !(intensity >= 0.0f && intensity <= 1.0f)) return false;
        if (dx <= dy) ++bounds.Width;
        else {
            ++bounds.Height;
            if (up) --bounds.Y;
        }
    }
    if (!Contains(dest.Get_Rect(), bounds) || !Contains({0, zb.Y, zb.Width, zb.Height}, bounds) ||
        !Contains({0, ab.Y, ab.Width, ab.Height}, bounds) || zb.Width != DepthBuffer->Get_Buffer_Width() ||
        ab.Width != AlphaBuffer->Get_Buffer_Width() ||
        (mode != SceneRasterMode::DepthGlowLine && ab.Width != zb.Width) || std::abs(1LL * endDepth - startDepth) > 65535) return false;
    const int dz = endDepth - startDepth;
    const unsigned length = (std::max)(dx, dy);
    const unsigned steps = aa ? length : (std::max)(length, unsigned(std::abs(dz)));
    if (!steps) return true;
    if (steps > 65535) return false;
    const int z0 = static_cast<unsigned short>(unsigned(startDepth) + DepthBuffer->Get_Scroll() +
        zb.Y - start.Y - clipY);
    auto* const depth = reinterpret_cast<unsigned short*>(
        DepthBuffer->Get_Buffer_Offset({bounds.X, bounds.Y - zb.Y}));
    if (!depth) return false;
    const bool lit = mode != SceneRasterMode::DepthGlowLine;
    auto* const alpha = lit ? reinterpret_cast<unsigned short*>(Shroud_Offset(*AlphaBuffer,
        {bounds.X - (aa ? ab.X : 0), bounds.Y - ab.Y}, bounds.Width, bounds.Height, true)) : nullptr;
    if (lit && !alpha) return false;

    BatchAppend append;
    const auto pendingBefore = batch.pending.size();
    try {
        const bool multiply = mode == SceneRasterMode::RgbMultiplyingLine;
        const unsigned extra = aa ? unsigned(ab.X) :
            (mode == SceneRasterMode::TrailLine || multiply) ? parameter : SpriteRasterRow::FlatDepth;
        batch.rows.push_back({0, 0, extra, dz, int(steps), unsigned(dx), unsigned(dy)});
        if (aa) {
            const SpriteRasterCommand c{bounds.X, bounds.Y, bounds.Width, bounds.Height, append.firstRow,
                intensity == 0 ? 0 : std::bit_cast<unsigned>(intensity), (parameter << 1) | unsigned(up),
                z0, tint, mode, unsigned(writeDepth)};
            batch.Queue({c, ReplayTarget::Planes(&dest, depth, zb.Width, alpha, ab.Width)});
            append.committed = true;
            return true;
        }
        // One command per <=32 spatial steps keeps the existing local bins and
        // partial replay bounded even when several Z steps share one pixel.
        const unsigned block = length <= 32 ? steps : 32 * steps / length;
        for (unsigned first = 0; first < steps; first += block) {
            const unsigned past = (std::min)(steps, first + block);
            const int x0 = Line_Level(first, dx, steps), x1 = Line_Level(past - 1, dx, steps);
            const int y0 = Line_Level(first, dy, steps), y1 = Line_Level(past - 1, dy, steps);
            const int y = start.Y + (up ? -y1 : y0);
            const SpriteRasterCommand c{start.X + x0, y, x1 - x0 + 1, y1 - y0 + 1, append.firstRow,
                first | (past << 16), unsigned(up), z0, tint, mode, unsigned(writeDepth)};
            auto* z = Blit_Wrap_Z_Buffer(Depth_Row(depth, zb.Width, y - bounds.Y) + x0);
            auto* a = lit ? Blit_Wrap_A_Buffer(Alpha_Row(alpha, ab.Width, y - bounds.Y) + (multiply ? 0 : x0)) : nullptr;
            batch.Queue({c, ReplayTarget::Planes(&dest, z, zb.Width, a, ab.Width)});
        }
        append.committed = true;
        return true;
    } catch (const std::bad_alloc&) {
        batch.pending.resize(pendingBefore);
        return false;
    }
}

bool Try_Queue_Gradient_Line(Surface& dest, const Point2D& start, const Point2D& end,
    unsigned from, unsigned to, float& step, float& position)
{
    const bool radar = &dest == Map.RadarSurface && SidebarSurface && Can_Queue_Sidebar(*SidebarSurface) &&
        !batch.capturing && !dest.Is_Direct_Draw() && dest.Can_Lock() && dest.Bytes_Per_Pixel() == 2;
    if ((!radar && !Can_Queue_Primitive(&dest)) || start.X > end.X || !dest.Get_Rect().Is_Point_Within(start) ||
        !dest.Get_Rect().Is_Point_Within(end) || !std::isfinite(step) || !(position >= 0 && position <= 1) ||
        (step && !std::isnormal(step)) || (position && !std::isnormal(position)) ||
        dest.Get_Width() > D3D11_REQ_TEXTURE2D_U_OR_V_DIMENSION ||
        dest.Get_Height() > D3D11_REQ_TEXTURE2D_U_OR_V_DIMENSION ||
        DSurface::RedLeft != 3 || DSurface::RedRight != 11 || DSurface::GreenLeft != 2 ||
        DSurface::GreenRight != 5 || DSurface::BlueLeft != 3 || DSurface::BlueRight != 0) return false;
    if (radar) {
        if (radarSource.lines && (radarSource.surface != &dest || radarSource.sealed) &&
            !Materialize_Radar_Gradients()) return false;
        if (!radarSource.lines) {
            try {
                radarSource.lines = std::make_shared<RadarGradients>();
                radarSource.surface = &dest;
            } catch (const std::bad_alloc&) {
                return false;
            }
        }
        if (radarSource.lines->Append(start, end, from, to, step, position)) return true;
        if (radarSource.lines->commands.empty()) radarSource = {};
        return false;
    }
    BatchAppend append;
    const auto pendingBefore = batch.pending.size();
    try {
        Build_Gradient_Line(start, end, from, to, step, position, append.firstRow,
            [&](const SpriteRasterCommand& c, const SpriteRasterRow& slope, bool first) {
                if (first) batch.rows.push_back(slope);
                batch.Queue({c, {&dest}});
            });
        append.committed = true;
        return true;
    } catch (const std::bad_alloc&) {
        batch.pending.resize(pendingBefore);
        return false;
    }
}

bool Try_Queue_Ellipse(Surface& dest, const Point2D& center, int rx, int ry,
    const Rect& clip, unsigned short color)
{
    if (!Can_Queue_Primitive(&dest) || rx < 0 || ry < 0 || !Contains(dest.Get_Rect(), clip)) return false;
    if (rx > 32767 || ry > 32767 || 2LL * rx * ry * (std::max)(rx, ry) > INT_MAX) return false;

    BatchAppend append;
    const auto pendingBefore = batch.pending.size();
    try {
        if (!rx || !ry) {
            // Both original do/while arcs terminate after their initial point.
            const auto dot = [&](Point2D p) {
                if (clip.Is_Point_Within(p)) Append_Solid(dest, {p.X, p.Y, 1, 1}, color);
            };
            dot(center);
            dot({center.X + rx, center.Y + ry});
            dot({center.X - rx, center.Y - ry});
        } else {
            batch.rows.push_back({0, 0, SpriteRasterRow::FlatDepth, 0, 0, unsigned(rx), unsigned(ry)});
            const auto arc = [&](bool steep, MidpointArc curve) {
                const int past = curve.Past(steep);
                // Two endpoints bound each monotone block of <=32 steps.
                // Binning one large rectangle would touch the entire interior.
                for (int first = 0; first < past; first += 32) {
                    const int last = (std::min)(first + 31, past - 1);
                    const int outer = curve.Across(first), inner = curve.Across(last);
                    const int left = steep ? inner : first, right = steep ? outer : last;
                    const int top = steep ? first : inner, bottom = steep ? last : outer;
                    const auto reflect = [&](bool west, bool north) {
                        const int x = center.X + (west ? -right : left);
                        const int y = center.Y + (north ? -bottom : top);
                        const Rect area = Intersect(clip, Rect(x, y, right - left + 1, bottom - top + 1));
                        if (!area.Is_Valid()) return;
                        const SpriteRasterCommand command{area.X, area.Y, area.Width, area.Height,
                            append.firstRow, unsigned(center.Y - area.Y), unsigned(steep), center.X - area.X,
                            color, SceneRasterMode::MidpointEllipse, 0};
                        batch.Queue({command, {&dest}});
                    };
                    reflect(false, false);
                    reflect(true, false);
                    reflect(false, true);
                    reflect(true, true);
                }
            };
            arc(false, {rx, ry});
            arc(true, {ry, rx});
        }
        append.committed = true;
        return true;
    } catch (const std::bad_alloc&) {
        batch.pending.resize(pendingBefore);
        return false;
    }
}

bool Try_Queue_Extension_Raster(Surface& dest, const Rect& area, const std::uint32_t* pixels)
{
    // Can_Queue_Primitive pins this to the composite. Permit its own tactical
    // lock, exactly like built-in primitives, but never defer a CPU borrow.
    if (!Can_Queue_Primitive(&dest) || !pixels || dest.Is_Direct_Draw() ||
        !CompositeSurface->Can_Defer_Primitive() ||
        area.X < 0 || area.Y < 0 || area.Width <= 0 || area.Height <= 0 ||
        area.Width > dest.Get_Width() - area.X || area.Height > dest.Get_Height() - area.Y) return false;
    const auto count = std::uint64_t(area.Width) * area.Height;
    if (count + batch.bytes.size() > UINT_MAX / 4u ||
        batch.rows.size() + unsigned(area.Height) > UINT_MAX) return false;

    BatchAppend append;
    try {
        // The DLL commonly passes a stack buffer and can reuse it on its
        // very next marker. Store_Bytes copies contiguous, aligned words.
        const auto offset = Store_Bytes(pixels, static_cast<unsigned>(count * 4u));
        const auto stride = unsigned(area.Width) * 4u;
        for (unsigned row = 0; row < unsigned(area.Height); ++row)
            batch.rows.push_back({offset + row * stride, stride, SpriteRasterRow::FlatDepth});
        const SpriteRasterCommand command{area.X, area.Y, area.Width, area.Height, append.firstRow,
            0, 0, 0, 0, SceneRasterMode::ExtensionArgb, 0};
        batch.Queue({command, {&dest}});
        append.committed = true;
    } catch (const std::bad_alloc&) {
        return false;
    }
    return true;
}

bool Try_Queue_Glyph(Surface& dest, int x, int y, int width, int height,
    const unsigned char* mask, int stride, int firstBit, unsigned short color, bool gray)
{
    if (!Glyph_Target_Ready(&dest) || !mask || x < 0 || y < 0 || width <= 0 || height <= 0 ||
        width > dest.Get_Width() - x || height > dest.Get_Height() - y ||
        stride <= 0 || firstBit < 0 || firstBit + static_cast<long long>(width) > (gray ? 1LL : 8LL) * stride) return false;
    const auto mode = gray ? SceneRasterMode::GlyphAlpha : SceneRasterMode::GlyphMask;
    mask += gray ? firstBit : firstBit / 8;
    const unsigned lead = gray ? 0 : firstBit & 7;
    const unsigned rowBytes = gray ? unsigned(width) : (lead + width + 7u) / 8u;
    const auto size = static_cast<std::size_t>(height - 1) * stride + rowBytes;
    if (size > UINT_MAX - 3u) return false;
    if (&dest == SidebarSurface)
        return Queue_Panel_Draw(dest, {{x, y, width, height}, mask, nullptr,
            stride, 0, static_cast<int>(lead), mode, color});

    BatchAppend append;
    try {
        // Glyphs may be replaced in place. Keep only the span between the
        // first and last visible bytes, retaining the source's row stride.
        const auto offset = Store_Bytes(mask, static_cast<unsigned>(size));
        for (int row = 0; row < height; ++row) {
            batch.rows.push_back({offset + static_cast<unsigned>(row) * stride, rowBytes,
                SpriteRasterRow::FlatDepth, 0, static_cast<int>(lead)});
        }
        const SpriteRasterCommand command{x, y, width, height, append.firstRow, 0, 0, 0, color,
            mode, 0};
        batch.Queue({command, {&dest}});
        append.committed = true;
    } catch (const std::bad_alloc&) {
        return false;
    }
    return true;
}

#include "game/gpu_scene_effects.inc"

bool Try_Queue_Spark(Surface& dest, int x, int y, int z, int red, int green, int blue)
{
    if (!batch.frameActive || !Sprites_Enabled() || batch.capturing || !DepthBuffer || !AlphaBuffer ||
        dest.Bytes_Per_Pixel() != 2 || !dest.Can_Lock(x, y) ||
        DSurface::RedLeft != 3 || DSurface::RedRight != 11 || DSurface::GreenLeft != 2 ||
        DSurface::GreenRight != 5 || DSurface::BlueLeft != 3 || DSurface::BlueRight != 0 ||
        static_cast<unsigned>(red | green | blue) > 255u) return false;
    const auto& zb = DepthBuffer->Get_Bounds();
    const auto& ab = AlphaBuffer->Get_Bounds();
    auto* depth = reinterpret_cast<unsigned short*>(DepthBuffer->Get_Buffer_Offset({x, y - zb.Y}));
    auto* alpha = reinterpret_cast<unsigned short*>(Shroud_Offset(*AlphaBuffer, {x, y - ab.Y}, 1, 1, true));
    if (!depth || !alpha) return false;

    BatchAppend append;
    try {
        const unsigned rgb = (red << 16) | (green << 8) | blue;
        const SpriteRasterCommand command{x, y, 1, 1, append.firstRow, 0, 0, z, rgb, SceneRasterMode::Spark, 0};
        batch.rows.push_back({0, 0, SpriteRasterRow::FlatDepth});
        batch.Queue({command, ReplayTarget::Planes(&dest, depth, zb.Width, alpha, ab.Width)});
        append.committed = true;
    } catch (const std::bad_alloc&) {
        return false;
    }
    return true;
}

bool Try_Queue_Spotlight(Surface& dest, const Rect& destClip, Rect destRect,
    const Surface& mask, const Rect& maskClip, Rect maskRect, unsigned flags)
{
    if (!Sprites_Enabled() || !batch.frameActive || batch.capturing
        || (&dest != CompositeSurface && &dest != TileSurface)
        || !DepthBuffer || !AlphaBuffer || dest.Bytes_Per_Pixel() != 2 || mask.Bytes_Per_Pixel() != 1
        || mask.Stride() < mask.Get_Width()) return false;

    if (!XSurface::Clip_Software_Copy(destRect, destClip, dest.Get_Rect(), maskRect, maskClip, mask.Get_Rect())) {
        return true;
    }
    const auto destPoint = destClip.Top_Left() + destRect.Top_Left();
    if (!dest.Can_Lock(destPoint.X, destPoint.Y)) return false;

    const auto* pixels = static_cast<const unsigned char*>(mask.Lock(maskClip.Top_Left() + maskRect.Top_Left()));
    if (!pixels) return false;

    const int pitch = mask.Stride();
    const auto width = static_cast<unsigned>(destRect.Width);
    BatchAppend append;
    try {
        // Allocate the clipped mask in one append, with no per-row padding.
        const auto size = std::size_t(width) * destRect.Height;
        batch.bytes.resize(append.bytesBefore + (size + 3) / 4);
        auto* out = reinterpret_cast<unsigned char*>(batch.bytes.data() + append.bytesBefore);
        unsigned offset = static_cast<unsigned>(append.bytesBefore * sizeof(unsigned));
        for (int y = 0; y < destRect.Height; ++y, offset += width) {
            std::memcpy(out + y * width, pixels + y * pitch, width);
            batch.rows.push_back({offset, width, SpriteRasterRow::FlatDepth});
        }
        const SpriteRasterCommand command{destPoint.X, destPoint.Y, destRect.Width, destRect.Height,
            append.firstRow, 0, 0, 0, flags, SceneRasterMode::Spotlight, 0};
        batch.Queue({command, {&dest}});
        append.committed = true;
        FrameCost::Add(FrameCost::SpotlightQueued);
    } catch (const std::bad_alloc&) {
        mask.Unlock();
        return false;
    }
    mask.Unlock();
    return true;
}

std::shared_ptr<const VoxelProjectionInput> Own_Clipped_Unit(const VoxelProjectionInput& input)
{
    // The shadow can outlive the draw. Reuse the same bounded ownership as
    // a visible vehicle (up to three parts), without creating a scene draw.
    auto owner = std::make_shared<OwnedVoxelProjection>(input, Rect(0, 0, 0, 0), OwnedVoxelProjection::Raw_Bytes(input));
    return {owner, &owner->projection};
}

std::shared_ptr<const VoxelProjectionInput> Last_Unit_Projection()
{
    // A shadow contour belongs to the hull, never its mirrored companion.
    auto count = batch.pending.size();
    if (count && batch.pending.back().command.Hull_Image()) --count;
    if (!count) return {};
    const auto& owner = batch.pending[count - 1].voxel;
    if (!owner || owner->projection.indexTranslation.empty()) return {};
    return {owner, &owner->projection};
}

bool Try_Queue_Voxel(const SpriteDraw& submission, const VoxelProjectionInput& projection, const Rect& sourceBounds,
    VoxelSurfaceContact contact, bool hullImage)
{
    const auto receiver = contact.receiver;
    const auto& [draw, input, output] = submission;
    const Rect atlas{0, 0, Dx11VoxelRaster::Width, Dx11VoxelRaster::Height};
    // Projected blends require the lighting table. Unlit RLE stays on the original blitter.
    if (draw.unlitBlend) return false;
    if (hullImage) {
        // Publish the pair only after *both* submissions succeed. Until then
        // the original actor still has its per-column contact fallback.
        if (draw.mode != SceneRasterMode::LitSprite || batch.pending.empty()) return false;
        const auto& hull = batch.pending.back();
        if (hull.target.surface != output.dest || !hull.voxel || hull.command.mode != SceneRasterMode::Voxel ||
            (hull.command.tint & 0xfe000000u) != 0xc0000000u) return false;
    }
    unsigned newLayers;
    const bool shadow = draw.mode == SceneRasterMode::ShadowSprite;
    // Dynamic vehicle shadows project actual VXL layers with a flat
    // coverage translation. The original footprint has a separate encoding.
    const bool directional = shadow && dynamicShadowOpacity && !projection.parts.empty()
        && projection.indexTranslation.size()==256;
    if (shadow != (directional || bool(projection.shadow))) return false;
    if (!receiver.empty() && (!directional || receiver.size() != std::size_t(draw.width) * draw.height)) return false;
    if (input.zShape || (!shadow && draw.mode != SceneRasterMode::LitSprite && !Is_Blend(draw.mode)
        && (!Is_Warp(draw.mode) || Is_Unlit_Warp(draw.mode))) || draw.depthWrite || draw.leadSkip ||
        draw.width != sourceBounds.Width || draw.height != sourceBounds.Height ||
        contact.groundRows < 0 || contact.groundRows > draw.height ||
        !Contains(atlas, sourceBounds) || !Can_Queue(submission) || !Is_Valid_Voxel_Projection(projection, &newLayers)) return false;

    // Only surviving draws need atlas space. Split them at submission, after
    // clipping, copies and software accesses have selected the actual commands.
    const auto newRawBytes = OwnedVoxelProjection::Raw_Bytes(projection);

    BatchAppend append;
    try {
        const unsigned radius = directional ? (dynamicShadowOpacity >> 9) & 3u : 0u;
        auto& hint = batch.voxelHints[VoxelPose::Bucket(projection, radius)];
        std::shared_ptr<const OwnedVoxelProjection> voxel;
        if (hint < batch.pending.size()) {
            const auto& prior = batch.pending[hint].voxel;
            if (prior && prior->x == unsigned(sourceBounds.X) && prior->y == unsigned(sourceBounds.Y) &&
                VoxelPose::Same(prior->projection, projection, radius)) voxel = prior;
        }
        if (!voxel) {
            YR_VXL_ADD(queue_misses,1);
            auto snapshot = std::make_shared<OwnedVoxelProjection>(projection, sourceBounds, newRawBytes);
            snapshot->layerCount = newLayers;
            snapshot->projection.shadowRadius = radius;
            voxel = std::move(snapshot);
        } else YR_VXL_ADD(queue_hits,1);
        static_assert(ECS::VoxelRows::MaxHeight == Dx11VoxelRaster::Height);
        ECS::VoxelRows layout{draw.height, contact.groundRows, 0, draw.depth};
        if (layout.groundRows) {
            const int top = draw.y - DepthBuffer->Get_Bounds().Y;
            layout.groundZ = static_cast<unsigned short>(DepthBuffer->Get_Scroll_Delta(top)) + contact.groundZAdjust;
        }
        // Terrain belongs to this draw, never to the shared VXL pose. The
        // CPU replay and both GPU shadow paths consume the same row lift.
        const auto lift = receiver.empty() ? SpriteRasterRow::FlatDepth
            : Store_Bytes(receiver.data(), unsigned(receiver.size()));
        layout.Emit([&](int y, int z) {
            if (lift != SpriteRasterRow::FlatDepth) {
                batch.rows.push_back({0, 0, lift + unsigned(y * draw.width), z, 0, 0, unsigned(draw.width)});
                return;
            }
            // The parity phase also matches a second blit starting at the bridge seam.
            const unsigned offset = draw.WarpPhase(y);
            batch.rows.push_back({0, 0, SpriteRasterRow::FlatDepth, z, 0, offset});
        });
        // Both halves use the same converter and brightness. Reuse the
        // captured 565/888 tables without a second full palette comparison.
        const auto shade = hullImage ? batch.pending.back().command.shadeOffset :
            shadow ? 0 : Store_Table(input.shadeTable, 256, SceneColors888::Role::Shades);
        const auto palette = hullImage ? batch.pending.back().command.paletteOffset :
            shadow ? 0 : Store_Table(input.palette, draw.paletteSize);
        const SpriteRasterCommand command{draw.x, draw.y, draw.width, draw.height,
            append.firstRow, shade, palette, draw.depth.z,
            // The atlas already contains the penumbra. Preserve only opacity.
            draw.tint | (directional ? (dynamicShadowOpacity & 511u) << 16 : 0u),
            draw.mode == SceneRasterMode::LitSprite ? SceneRasterMode::Voxel : draw.mode, 0};
        auto pending = Bind_Pending(command, draw, output);
        // A slope's lift mask and a factory/bridge's ground band are
        // evaluated at the original footprint. Do not slide them off it.
        if (!receiver.empty() || layout.groundRows) pending.selection.phase = 255;
        pending.voxel = std::move(voxel);
        batch.Queue(std::move(pending));
        if (hullImage) {
            auto& body = batch.pending[batch.pending.size() - 2].command;
            auto& image = batch.pending.back().command;
            body.tint = SpriteRasterCommand::HullBody | (body.tint & 65535u);
            image.tint = SpriteRasterCommand::HullImage | (image.tint & 65535u);
        }
        hint = unsigned(batch.pending.size()-1);
        FrameCost::Add(FrameCost::VoxelQueued);
        append.committed = true;
        return true;
    } catch (const std::bad_alloc&) {
        return false;
    }
}

void Flush_Sprite_Batch()
{
    Sync_Producer_World();
    batch.base.deferred.Restore();
    batch.visible.source = nullptr;
    batch.base.tile = nullptr;
    batch.terrain = {};
    batch.reusingTerrain = false;
    if (!Materialize_Radar_Gradients()) return;
    FrameCost::Timer cost(FrameCost::ReplayFlush, !batch.pending.empty());
    if (!batch.pending.empty()) {
        FrameCost::Add(FrameCost::FlushReplays);
        FrameCost::Add(FrameCost::ReplayCommands, static_cast<unsigned>(batch.pending.size()));
        Trace_Gpu_Path("replay_flush", "explicit", batch.pending.size());
    }
    for (auto it = batch.pending.begin(); it != batch.pending.end(); ++it) {
        if (Replay(*it)) continue;
        batch.pending.erase(batch.pending.begin(), it);
        return;
    }
    batch.pending.clear();
    batch.terrainDestination = nullptr;
}

void Flush_Before_Plane_Release()
{
    terrainHandoff.Forget_Rings();
    Flush_Sprite_Batch();
    // A failed draw and its successors can only retry while both original
    // rings are live. Retire the remaining frame before either ring is freed.
    if (!batch.pending.empty()) Discard_Battlefield_Frame();
}

} // namespace YR::Display
