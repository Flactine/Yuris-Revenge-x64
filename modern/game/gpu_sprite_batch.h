// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "world_frame_lifetime.h"
#include "ecs/sprite_view.h"
#include <cstddef>
#include <cstdint>
#include <span>

class Surface;
class RLEBlitter;
class Point2D;
template<class T> class TRect;
using Rect = TRect<int>;

namespace YR::Display {

struct TerrainDiamond;
struct TileWaterMask;
enum class SceneRasterMode : unsigned;

#ifdef YR_SPRITE_OFFSCREEN_CHECK
struct SpriteRasterInput;
struct SpriteRasterCommand;

// Exercise the linked production queue without a window or presenter.
// The fixture supplies an isolated thread and owns all surfaces and rings.
class OffscreenSpriteFrame {
public:
    OffscreenSpriteFrame();
    ~OffscreenSpriteFrame();
    OffscreenSpriteFrame(const OffscreenSpriteFrame&) = delete;
    OffscreenSpriteFrame& operator=(const OffscreenSpriteFrame&) = delete;
    std::size_t Pending_Count() const;
    const SpriteRasterCommand& Pending_Command(std::size_t index) const;
    bool Replay_Pending(std::size_t index) const;
    // Borrow only through the current surface lock, before replay or republish.
    SpriteRasterInput Borrow_Scene(const void* pixels, std::size_t pitch) const;
};
#endif

class SpriteFrameScope {
public:
    explicit SpriteFrameScope(bool eligible, bool mainWorld = false);
    // A parallel producer records only offscreen surfaces. Rejoin the
    // exact old paint before a native sidebar or primary publication.
    static bool CanRecord() noexcept;
    bool Recording() const noexcept;
    bool ContinueRecording() const;
    static bool BeforePrimary(bool sidebar = false);
    ~SpriteFrameScope();
    explicit operator bool() const { return active; }
    bool Active() const { return active; }
    SpriteFrameScope(const SpriteFrameScope&) = delete;
    SpriteFrameScope& operator=(const SpriteFrameScope&) = delete;

private:
    void* mutex = nullptr;
    bool active = false;
};

class SpriteLockScope {
public:
    explicit SpriteLockScope(const Surface* first, const Surface* second = nullptr);
    ~SpriteLockScope();
    SpriteLockScope(const SpriteLockScope&) = delete;
    SpriteLockScope& operator=(const SpriteLockScope&) = delete;

    bool Covers(const Surface* surface) const;
    // A failed preparation cannot authorize this or any nested pixel lock.
    void Require_Access(const Surface* surface)
    {
        if (first == surface) retryFirst = true;
        if (second == surface) retrySecond = true;
    }

private:
    const SpriteLockScope* parent;
    const Surface* first;
    const Surface* second;
    bool retryFirst = false, retrySecond = false;
};

class SpriteAccessScope {
public:
    SpriteAccessScope(Surface* dest, const Rect& destRect,
        const Surface* source = nullptr, const Rect* sourceRect = nullptr);

private:
    SpriteLockScope locks;
};

class TerrainAccessScope {
public:
    TerrainAccessScope(Surface* dest, const TerrainDiamond& diamond);

private:
    SpriteLockScope locks;
};

class SpriteCopyScope {
public:
    SpriteCopyScope(Surface* dest, const Rect& destRect, const Surface* source, const Rect& sourceRect);
    ~SpriteCopyScope();
    // For the opaque, unscaled tactical copy only. False requests the original blit.
    bool Copy_Terrain_Base();
    static bool Can_Reuse_Background(const Surface& dest, const Rect& area, const Surface& source);
    bool Copy_Visible_Base();
    void Commit();

private:
    friend bool Pan_Terrain_Frame(const Rect&, const Rect&);
    SpriteCopyScope(Surface* dest, const Rect& destRect, const Surface* source, const Rect& sourceRect, bool pan);
    SpriteLockScope locks;
    Surface* dest;
    const Surface* source;
    const Rect& destRect;
    const Rect& sourceRect;
    bool tracksCopies;
    bool trackedColor = false;
    // Only a prepared replacement of the visible scene has a revision.
    std::uint64_t destinationVersion{};
    const SpriteCopyScope* parent;
    friend class SpriteAccessScope;
};

class SpritePresentScope {
public:
    explicit SpritePresentScope(const Surface* surface);
    ~SpritePresentScope();
    explicit operator bool() const { return acquired; }
    SpritePresentScope(const SpritePresentScope&) = delete;
    SpritePresentScope& operator=(const SpritePresentScope&) = delete;

private:
    void* mutex = nullptr;
    bool acquired = true;
};

class Dx11Presenter;
void Note_Terrain_Clear(const Surface& surface, unsigned short color) noexcept;
void Set_Scene_Pan(int dx, int dy) noexcept;
class BattlePresentTail;
void Prepare_Terrain_Pan(const Rect& source, const Rect& destination, const BattlePresentTail& previous) noexcept;
bool Begin_Terrain_Frame(const Rect& view, bool full);
void Invalidate_Terrain_Frame() noexcept;
// Discard only after replacing the primary and world planes together, or
// when abandoning a partial pan before a compulsory full background redraw.
void Discard_Battlefield_Frame() noexcept;
bool Move_Terrain_Color(const Rect& destRect, const Rect& sourceRect);
bool Pan_Terrain_Frame(const Rect& destRect, const Rect& sourceRect);
struct Rgb565FrameView;
struct VoxelProjectionInput;
struct PendingSceneComposition;
namespace SpriteDetail { struct PublishedScene; class WorldGeometry; }
bool Stage_World_Geometry(Dx11Presenter& presenter, SpriteDetail::WorldGeometry& geometry) noexcept;

// Window-thread scope. The presenter must outlive its paint and deferred
// recipient (GameDisplay declares it first). Only the ticket and sealed
// inputs are transferable. A dispatched recipient joins on abandonment.
class PendingWorldRaster final {
public:
    explicit PendingWorldRaster(Dx11Presenter& owner, SpriteDetail::WorldGeometry* prepared = nullptr) noexcept
        : presenter(owner), geometry(prepared) {}
    PendingWorldRaster(const PendingWorldRaster&) = delete;
    PendingWorldRaster& operator=(const PendingWorldRaster&) = delete;
    ~PendingWorldRaster();
    explicit operator bool() const noexcept { return bool(ticket); }
    long Submit(PendingSceneComposition& composite);
    // Transfer an accepted, unlocked draw into the display's single pending
    // slot. The owner must join even on cancellation before releasing storage.
    bool Dispatch(PendingWorldRaster& pending) noexcept;
    long Collect(PendingSceneComposition& composite, bool cancel) noexcept;
    std::uint64_t Serial() const noexcept { return ticket.serial; }
    // Window owner only. Does not inspect buffers being read by the worker.
    bool Current() const noexcept;
private:
    friend struct SpriteDetail::PublishedScene;
    friend bool Try_Present_Sprites(Dx11Presenter&, Rgb565FrameView&, bool, long&, PendingWorldRaster*);
    Dx11Presenter& presenter;
    SpriteDetail::WorldTicket ticket{};
    bool dispatched{};
    // Used only at seal time under the synchronous source borrow.
    SpriteDetail::WorldGeometry* geometry{};
    std::int64_t traceStart{}, traceReady{};
};

bool Sprite_Raster_In_Flight() noexcept;
bool Try_Present_Sprites(Dx11Presenter& presenter, Rgb565FrameView& frame, bool baseChanged, long& result,
    PendingWorldRaster* pending = nullptr);
void Release_Sprite_Device() noexcept;
void Forget_Sprite_Surface(const Surface* surface);
bool Try_Copy_Sidebar_Base(Surface& dest, const Rect& destRect, const Surface& source, const Rect& sourceRect);

class SpriteBatchScope {
public:
    explicit SpriteBatchScope(Surface* target);
    ~SpriteBatchScope();
    SpriteBatchScope(const SpriteBatchScope&) = delete;
    SpriteBatchScope& operator=(const SpriteBatchScope&) = delete;

private:
    bool owner = false;
};

class SpriteCaptureGuard {
public:
    SpriteCaptureGuard(Surface& target, bool eligible);
    ~SpriteCaptureGuard();
    SpriteCaptureGuard(const SpriteCaptureGuard&) = delete;
    SpriteCaptureGuard& operator=(const SpriteCaptureGuard&) = delete;
    explicit operator bool() const { return capturing; }

private:
    bool capturing = false;
};

class TerrainBatchScope {
public:
    explicit TerrainBatchScope(Surface* target);
    ~TerrainBatchScope();
    TerrainBatchScope(const TerrainBatchScope&) = delete;
    TerrainBatchScope& operator=(const TerrainBatchScope&) = delete;

private:
    bool owner = false;
};

class TerrainCaptureGuard {
public:
    TerrainCaptureGuard(Surface& target, bool eligible);
    ~TerrainCaptureGuard();
    TerrainCaptureGuard(const TerrainCaptureGuard&) = delete;
    TerrainCaptureGuard& operator=(const TerrainCaptureGuard&) = delete;
    explicit operator bool() const { return capturing; }

private:
    bool capturing = false;
};

struct TerrainDraw {
    Surface* dest;
    unsigned short* destPixels;
    int pitch;
    const unsigned char* indices;
    const unsigned char* zShape;
    unsigned short* depth;
    int depthStride;
    unsigned short* alpha;
    int alphaStride;
    int baseZ;
    const unsigned short* shadeTable;
    const unsigned short* palette;
    int paletteSize;
    unsigned tileType = 0;
    int level = -1, ramp = -1;
    const TileWaterMask* water = nullptr; // Borrowed only during queueing.
    unsigned waterStart = 0; // Unclipped source offset of the first extra row.
};

bool Try_Queue_Terrain(const TerrainDraw& draw, const TerrainDiamond& diamond);
bool Try_Queue_Terrain_Extra(const TerrainDraw& draw, const Rect& bounds, int imageStride);

// Borrow only during capture. The batch owns packed rows, table contents
// and alias metadata before any caller can reuse the source or palette.
struct SpriteInput {
    const unsigned char* encoded{};
    const signed char* zShape{};
    const unsigned short* shadeTable{};
    const unsigned short* palette{};
};

// Only the original ordered pending draw may retain these bindings for
// software replay. Published commands address the captured scene by offset.
struct SpriteTarget {
    Surface* dest{};
    unsigned short* destPixels{};
    unsigned short* depth{};
    unsigned short* alpha{};
};

struct SpriteDraw {
    ECS::SpriteView view;
    SpriteInput input;
    SpriteTarget target;
};

bool Is_Sprite_Capture_Active(const Surface* surface);
enum class SpriteBlit { Direct, Rle };
bool Configure_Sprite(SpriteDraw& draw, const RLEBlitter& blitter, int alpha, unsigned short tint, SpriteBlit path);
bool Try_Queue_Sprite(const SpriteDraw& draw);
// Zero available means only the signed Z samples borrow the packed target.
// available is the resolved prefix. capacity also includes untouched trailing storage.
bool Try_Queue_Shared_RLE(const SpriteDraw& draw, std::size_t available, bool sharedDepth, std::size_t capacity);
bool Try_Queue_Spark(Surface& dest, int x, int y, int z, int red, int green, int blue);
bool Can_Queue_Glyphs(const Surface* dest);
// The tactical foreground holds one lock for the pass without borrowing pixels.
// A nested lock still requires immediate writes through the borrowed pointer.
class PrimitiveBatchScope {
public:
    explicit PrimitiveBatchScope(const Surface* target);
    ~PrimitiveBatchScope();
    PrimitiveBatchScope(const PrimitiveBatchScope&) = delete;
    PrimitiveBatchScope& operator=(const PrimitiveBatchScope&) = delete;
    static bool Covers(const Surface* target);
private:
    const Surface* previous;
};

bool Try_Queue_Fill(Surface& dest, const Rect& bounds, unsigned short color);
bool Try_Queue_Surface_Pixel(Surface& dest, const Point2D& point, unsigned short color);
bool Try_Queue_Surface_Copy(Surface& dest, const Rect& destClip, Rect target,
    const Surface& source, const Rect& sourceClip, Rect samples, bool transparent);
// Clipped absolute bounds, with the original ratio and destination clipping phase.
bool Try_Queue_Scaled_Copy(Surface& dest, const Rect& target, const Surface& source, const Rect& samples,
    const Rect& destRect, const Rect& sourceRect, Point2D skipped, bool transparent);
bool Try_Queue_Blended_Fill(Surface& dest, const Rect& bounds, unsigned short color, unsigned opacity);
// Absolute clipped endpoints, ordered by increasing X as in XSurface::Draw_Line.
bool Try_Queue_Line(Surface& dest, const Point2D& start, const Point2D& end, unsigned short color,
    const bool* pattern = nullptr, int phase = 0, int direction = 1);
bool Try_Queue_Masked_Line(Surface& dest, const Point2D& start, const Point2D& end, unsigned short color,
    bool drawOnZeroAlpha, const bool* pattern = nullptr, int phase = 0, int direction = 1);
// Tactical-local endpoints. Both inks are 0xRRGGBB, including opaque black.
void Draw_Laser(Surface& dest, const Rect& clip, Point2D start, Point2D end, int startZ, int endZ,
    int thickness, unsigned inner, unsigned outer, float intensity);

bool Try_Queue_Depth_Line(Surface& dest, const Point2D& start, const Point2D& end, int clipY,
    int startDepth, int endDepth, bool writeDepth, SceneRasterMode mode, unsigned tint,
    unsigned parameter = 0, float intensity = 0.0f);
bool Try_Queue_Gradient_Line(Surface& dest, const Point2D& start, const Point2D& end,
    unsigned from, unsigned to, float& step, float& position);
bool Try_Queue_Ellipse(Surface& dest, const Point2D& center, int rx, int ry,
    const Rect& clip, unsigned short color);
bool Try_Queue_Extension_Raster(Surface& dest, const Rect& area, const std::uint32_t* pixels);
bool Try_Queue_Glyph(Surface& dest, int x, int y, int width, int height,
    const unsigned char* mask, int stride, int firstBit, unsigned short color, bool gray = false);
bool Try_Queue_Spotlight(Surface& dest, const Rect& destClip, Rect destRect,
    const Surface& mask, const Rect& maskClip, Rect maskRect, unsigned flags);
// A projected pose can be shared by draws with different bridge seams
// and terrain. Receiver bytes are borrowed only through this submission.
struct VoxelSurfaceContact {
    int groundRows{}, groundZAdjust{};
    std::span<const unsigned char> receiver{};
};
bool Try_Queue_Voxel(const SpriteDraw& draw, const VoxelProjectionInput& projection,
    const Rect& sourceBounds, VoxelSurfaceContact contact = {}, bool hullImage = false);
void Flush_Sprite_Batch();
void Flush_Before_Plane_Release();
bool Flush_Before_Surface_Access(const Surface* surface);
// Only for internal synchronous copies. Resolve all pending draws, then
// discard the returned address before unlocking. Never pass it to a caller,
// plugin, writer thread or cache. An ordinary external Lock stays tracked.
[[nodiscard]] const void* Lock_Frame_Copy(const Surface& surface, const Point2D& point);
enum class PixelAccess { Read, Write };
void* Lock_Sprite_Pixel(const Surface& surface, const Point2D& point, PixelAccess access);

} // namespace YR::Display
