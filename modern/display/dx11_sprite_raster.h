// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>

#include "dx11_voxel_raster.h"
#include "scene_plane_damage.h"
#include "water_settings.h"
#include "../terrain/dx11_tile.h"

struct ID3D11Device;
struct ID3D11DeviceContext;
struct ID3D11ShaderResourceView;

namespace YR::Display {

namespace RasterBins { class Preparation; }

struct RadarMap;
struct ColorOutput888;
struct RenderSubmission;
struct BloomSettings;

enum class SceneRasterMode : unsigned {
    LitSprite = 0,
    ShadowSprite = 1,
    Terrain = 2,
    TerrainDepth = 3,
    Spotlight = 4,
    Voxel = 5,
    TerrainExtra = 6,
    TerrainExtraDepth = 7,
    Blend25 = 8,
    Blend50 = 9,
    Blend75 = 10,
    Spark = 11, // One RGB888 point in tint, read-only scene depth.
    GlyphMask = 12, // MSB-first text mask with RGB565 ink in tint.
    IndexedSprite = 13, // Raw 8-bit indices, zero transparent, lit and depth-tested.
    Solid = 14, // RGB565 rectangle or point; all rows share one empty descriptor.
    Warp25 = 15,
    Warp50 = 16,
    Warp75 = 17,
    Warp25Unlit = 18,
    Warp50Unlit = 19,
    Warp75Unlit = 20,
    Laser = 0x308,
    PingPongGradient = 0x307,
    RgbMultiplyingLine = 0x306,
    TrailLine = 0x305,
    DepthAntialiasLine = 0x304,
    DepthShadedLine = 0x303,
    DepthGlowLine = 0x302,
    MidpointEllipse = 0x301, // One clipped quadrant block. Relative center in baseZ/shadeOffset.
    ParametricLine = 0x300, // Ordinary XSurface lines share the integer slope and dash representation.
    MaskedLine = 21, // RGB565 line gated by zero/nonzero scene alpha, no Z test or write.
    HudImage = 22, // Direct RGB565 rows. Tint 1 skips zero pixels (observer art).
    HudShade = 23, // Owner-draw black backdrop. Tint = 255 - alpha, one empty row.
    GlyphAlpha = 24, // 8-bit grayscale coverage, RGB565 ink in tint.
    Wave = 0x400, // Ordered scene samples, read-only depth.
    Ripple = 0x401, // Mirrored ion-blast displacement mask.
    Chrono = 0x402, // Rotation samples a frozen scene, never the prior transition frame.
    Radar = 0x403, // Retained terrain and visibility/house data, no scene depth access.
    RadarAlarm = 0x404, // One clipped gradient edge, endpoints in shadeOffset/paletteOffset.
    WhiteBlend = 0x405, // In-place channel-wise fade toward white.
    WaterWake = 0x406, // Local water slope only. No color, depth or sprite rows.
    LocalLight = 0x407, // Binned point or segment. No rows, palette or Z writes.
};

constexpr bool Is_Transition(SceneRasterMode mode)
{
    return mode == SceneRasterMode::Chrono || mode == SceneRasterMode::WhiteBlend;
}

constexpr bool Is_Blend(SceneRasterMode mode)
{
    return mode >= SceneRasterMode::Blend25 && mode <= SceneRasterMode::Blend75;
}

constexpr bool Is_Warp(SceneRasterMode mode)
{
    return mode >= SceneRasterMode::Warp25 && mode <= SceneRasterMode::Warp75Unlit;
}

constexpr bool Is_Unlit_Warp(SceneRasterMode mode)
{
    return mode >= SceneRasterMode::Warp25Unlit && mode <= SceneRasterMode::Warp75Unlit;
}

constexpr bool Is_Terrain_Extra(SceneRasterMode mode)
{
    return mode == SceneRasterMode::TerrainExtra || mode == SceneRasterMode::TerrainExtraDepth;
}

constexpr bool Has_Terrain_Depth(SceneRasterMode mode)
{
    return mode == SceneRasterMode::TerrainDepth || mode == SceneRasterMode::TerrainExtraDepth;
}

constexpr bool Is_Terrain(SceneRasterMode mode)
{
    return mode == SceneRasterMode::Terrain || mode == SceneRasterMode::TerrainDepth || Is_Terrain_Extra(mode);
}

struct SpriteRasterCommand {
    static constexpr unsigned NoVoxel = 0xffffffffu;
    static constexpr unsigned NoShade = 0xffffffffu; // Unlit RLE blends and HUD art use raw palette indices.
    static constexpr unsigned BuildingEmission = 0x80000000u;

    int x;
    int y;
    int width;
    int height;
    unsigned firstRow;
    unsigned shadeOffset; // Solid: 0 for opaque, otherwise Fill_Rect_Trans weight + 1.
    unsigned paletteOffset;
    int baseZ;
    unsigned tint;
    SceneRasterMode mode = SceneRasterMode::LitSprite;
    unsigned depthWrite = 1; // Depth-tested sprites can leave the depth plane unchanged.
    unsigned voxelSlot = NoVoxel;
    // Without a voxel, ordered RLE reuses X for the original byte pitch
    // and Y for the first Z sample relative to the draw's top left.
    // Bias keeps zero available for inputs entirely in the byte snapshot.
    static constexpr unsigned AliasOrigin = 0x80000000u;
    static constexpr unsigned OrderedByteLimit = 65536; // Bound the dependent walk in one dispatch.
    unsigned voxelX = 0;
    unsigned voxelY = 0;
    // A CPU-resolved SHP keeps its water profile in Y. X cannot be
    // 0xffffffff for a valid pitch or a crop header in a D3D11 buffer.
    // TMPs continue using the spare Y word.
    static constexpr unsigned MaterializedLight = 0xffffffffu;
    bool Light_Only() const
    {
        return voxelSlot == NoVoxel && ((voxelX == MaterializedLight &&
            (mode == SceneRasterMode::LitSprite || mode == SceneRasterMode::IndexedSprite)) ||
            (!voxelX && voxelY == MaterializedLight && Is_Terrain(mode)));
    }
    float emission = 0; // Linear-light energy multiplier; zero never emits.
    unsigned emissionPaletteOffset = NoShade;
    // Optional facade bytes. The high bit selects interleaved gain and
    // height. The immutable stream and the 72-byte command stay shared
    // between the CPU replay, the clipped publication and the GPU raster.
    unsigned lightOffset{}, lightStride{};
    static constexpr unsigned PairedLight = 0x80000000u;
    // 01 in the two high bits selects an RGB companion plane. The existing
    // paired facade encodings start with 1, ordinary gain strides with 00.
    static constexpr unsigned RgbPlane=0x40000000u;
    bool Has_RGB() const { return (lightStride&0xc0000000u)==RgbPlane; }
    static constexpr unsigned RgbEmission=0x10000000u;
    bool Has_Emission_RGB() const { return Has_RGB() && (lightStride & RgbEmission); }
    unsigned Light_Step() const { return Has_RGB() ? (Has_Emission_RGB() ? 8u : 4u) : (lightStride >> 31) + 1u; }
    unsigned Light_Index(unsigned index) const {
        return Has_RGB() && (index<16 || index>31) ? (lightStride>>20)&255u : index;
    }
    unsigned short Apply_Light(unsigned short color,const unsigned char* data,unsigned index,bool visible=true,unsigned daylight=0) const {
        if (!Has_RGB()) return Relight(color,*data);
        const bool team=index>=16 && index<=31;
        const unsigned level=(lightStride>>12)&255u;
        if (!level) return color;
        const bool glow=visible && Has_Emission_RGB();
        auto lit=[&](unsigned channel,unsigned shift,unsigned limit) {
            const auto base=(color>>shift)&limit;
            auto c=team ? base : (data[channel]*base+level/2)/level;
            if (c>limit) c=limit;
            if (glow && data[4+channel]) {
                unsigned core=data[4+channel];
                if (daylight) {
                    const unsigned t=(daylight>>(8*channel))&255u;
                    core=t ? (core*255+t/2)/t : 255;
                    if (core>255) core=255;
                }
                c+=((limit-c)*core+127)/255;
            }
            return c<<shift;
        };
        return static_cast<unsigned short>(lit(2,11,31)|lit(1,5,63)|lit(0,0,31));
    }
    // Paired rows are at most 4096 bytes. Bits 13..14 identify the
    // measured layer, 15 suppresses applying a cached directional gain,
    // 16..30 identify the measurement, independently of object ownership.
    static constexpr unsigned MeasureOnly = 0x8000u;
    unsigned Light_Pitch() const {
        return Has_RGB() ? lightStride&4095u : (lightStride & PairedLight) ? lightStride&8191u : lightStride;
    }
    unsigned Light_Byte(unsigned column, unsigned row) const
    {
        return lightOffset + row * Light_Pitch() + column * Light_Step();
    }
    std::uint64_t Light_Bytes() const
    {
        return std::uint64_t(height - 1) * Light_Pitch() + std::uint64_t(width) * Light_Step();
    }
    unsigned short Relight(unsigned short color, unsigned gain) const
    {
        if ((lightStride & (PairedLight | MeasureOnly)) == (PairedLight | MeasureOnly)) return color;
        const auto channel=[&](unsigned shift,unsigned limit) {
            const unsigned value=(((color>>shift)&limit)*gain+64u)>>7;
            return (value>limit ? limit : value)<<shift;
        };
        return static_cast<unsigned short>(channel(11,31)|channel(5,63)|channel(0,31));
    }
    unsigned Emission_Table() const { return emissionPaletteOffset & ~BuildingEmission; }

    // TMP commands have no facade. Keep their level/ramp in lightOffset
    // with zero stride so retained and replayed commands have identical data.
    static constexpr unsigned Tile_Geometry(int level, int ramp)
    {
        return unsigned(level) <= 63 && unsigned(ramp) <= 20 ?
            0x8000u | (unsigned(level) << 9) | (unsigned(ramp) << 4) : 0;
    }
    // Keep the low RGB565 tint zero for CPU replay and bits 16..23 intact
    // for the render API. Only TMP commands use bits 24..25 as a water mode.
    static constexpr unsigned Tile_Material(unsigned type, TileWaterMask::Kind water = TileWaterMask::Automatic)
    {
        return ((type & 255u) << 16) | (unsigned(water) << 24);
    }
    bool Masked_Tile() const { return (tint >> 24) == TileWaterMask::Mixed; }
    bool Water_Material() const
    {
        if (!Is_Terrain(mode)) return false;
        const auto type = (tint >> 16) & 255u;
        return (tint >> 24) || (type >= 7 && type <= 10);
    }
    bool Water_Tile() const { return Water_Material() && (tint >> 24) != TileWaterMask::Bank; }

    // Carry the animation phase through the ordinary clipped sprite queue.
    // RGB565 replay ignores these bits, including on translucent WAKE art.
    void Set_Wake(unsigned phase) { tint = (tint & 65535u) | 0x40000000u | ((phase & 255u) << 16); }
    bool Has_Wake() const
    {
        return (tint & 0xc0000000u) == 0x40000000u && Can_Reflect();
    }

    SpriteRasterCommand Wake_Area(int left, int top, int right, int bottom) const
    {
        const int cx = x + width / 2, cy = y + height / 2;
        const int l = (std::max)(left, cx - 40), t = (std::max)(top, cy - 20);
        return {l, t, (std::min)(right, cx + 40) - l, (std::min)(bottom, cy + 20) - t,
            0, unsigned(cy), 0, cx, (tint >> 16) & 255u, SceneRasterMode::WaterWake, 0};
    }

    // WaterWake uses paletteOffset=0 for WAKE art. A blast instead supplies
    // its maximum radius. Clip only its bounds, leaving the origin stationary.
    static SpriteRasterCommand Impact_Area(int cx, int cy, int radius, unsigned phase,
        int left, int top, int right, int bottom)
    {
        const int dx = 12 + int((radius - 12) * phase / 255);
        const int dy = (dx + 1) / 2;
        const int l = (std::max)(left, cx - dx), t = (std::max)(top, cy - dy);
        return {l, t, (std::min)(right, cx + dx + 1) - l, (std::min)(bottom, cy + dy + 1) - t,
            0, unsigned(cy), unsigned(radius), cx, phase, SceneRasterMode::WaterWake, 0};
    }

    // These modes only consume RGB565. Keep the mirror line relative to the
    // clipped sprite so translated/retained commands need no side table.
    bool Can_Reflect() const
    {
        return mode == SceneRasterMode::LitSprite || mode == SceneRasterMode::IndexedSprite ||
            mode == SceneRasterMode::Voxel || Is_Blend(mode);
    }

    void Set_Water_Line(int relative)
    {
        tint &= 0xffffu;
        if (unsigned(relative) < 16384u) tint |= 0x80000000u | (unsigned(relative) << 16);
    }

    // A D3D11 scene is at most 16384 rows. The other half of the relative
    // row range identifies adjacent body/turret commands, even after clipping
    // or a CPU lock materializes a VXL as an indexed sprite.
    bool Mobile_Water_Contact() const
    {
        return (tint & 0xc0000000u) == 0xc0000000u && Can_Reflect();
    }

    // Non-voxel SHPs have a spare word. Pack signed tip X relative to
    // the clipped sprite, left/right runs in cells, wall levels and the
    // elevated axis inset in two-pixel steps. Twelve levels cover even
    // the deepest compressed reflection and keep MaterializedLight unique.
    void Set_Water_Profile(WaterProfile profile)
    {
        if (profile.contact != WaterProfile::Contact::Line) {
            // The serial only distinguishes consecutive actors. A stroke
            // carries its SHP heading so the submerged half can be behind
            // the shoulders in any screen direction, including upwards.
            unsigned kind = 0xc0000000u;
            if (profile.contact == WaterProfile::Contact::Swimmer) {
                kind = 0xe0000000u;
                if (unsigned(profile.swimFacing) < 8u)
                    kind = 0xf0000000u | (unsigned(profile.swimFacing) << 25);
            }
            tint = (tint & 65535u) | kind | ((unsigned(profile.x) & 511u) << 16);
            return;
        }
        Set_Water_Line(profile.y - y);
        if (!profile.wall || Ordered_RLE() || voxelSlot != NoVoxel || mode == SceneRasterMode::Voxel) return;
        const int tip = profile.x - x;
        if (tip < -2048 || tip > 2047) return;
        const unsigned levels = (std::min)(12u, (unsigned(profile.wall) + 14u) / 15u);
        voxelY = (unsigned(tip) & 4095u) | (unsigned(profile.left) << 12) |
            (unsigned(profile.right) << 18) | (levels << 24) | (unsigned(profile.upperInset / 2) << 28);
    }

    void Clip_Water_Profile(int left, int top)
    {
        if (!Can_Reflect() || (tint & 0xc0000000u) != 0x80000000u) return;
        Set_Water_Line(int((tint >> 16) & 0x7fff) - top);
        if (voxelY && voxelY != MaterializedLight && !Ordered_RLE() && voxelSlot == NoVoxel &&
            mode != SceneRasterMode::Voxel)
            voxelY = (voxelY & ~4095u) | ((voxelY - unsigned(left)) & 4095u);
    }

    static constexpr SpriteRasterCommand Base_Update(int x, int y, unsigned row)
    {
        return {x, y, 1, 1, row, 0, 0, 0, 0, SceneRasterMode::WhiteBlend, 0};
    }

    constexpr void Bind_Voxel(unsigned slot, unsigned left, unsigned top)
    {
        voxelSlot = slot;
        voxelX = left;
        voxelY = top;
    }
    constexpr void Bind_Ordered_RLE(unsigned pitch, unsigned depthOrigin)
    {
        voxelSlot = NoVoxel;
        voxelX = pitch;
        voxelY = depthOrigin;
    }
    constexpr void Bind_Crop(unsigned word) { voxelX = AliasOrigin | word; }
    constexpr unsigned Ordered_Pitch() const { return voxelX; } // After resolving a crop.
    constexpr unsigned Depth_Origin() const { return voxelY; }
    bool Ordered_RLE() const { return voxelSlot == NoVoxel && voxelX != 0 && !Light_Only(); }
    bool Cropped_RLE() const { return Ordered_RLE() && (voxelX & AliasOrigin); }
    unsigned Crop_Word() const { return voxelX & ~AliasOrigin; }
    bool Unlit() const { return Is_Unlit_Warp(mode) || (Is_Blend(mode) && shadeOffset == NoShade); }
};

inline bool Is_Hud_Art(const SpriteRasterCommand& c)
{
    return c.shadeOffset == SpriteRasterCommand::NoShade && c.baseZ == -1 && !c.depthWrite &&
        (c.mode == SceneRasterMode::IndexedSprite || c.mode == SceneRasterMode::LitSprite || Is_Blend(c.mode));
}

// HudImage has no palette, lighting or Z. For horizontal stretches these
// fields hold the original source width, destination width and remainder
// at the clipped left edge. A direct image has both widths zero.
inline unsigned Hud_Image_Row_Bytes(const SpriteRasterCommand& image)
{
    if (image.width <= 0) return 0;
    const unsigned src = image.shadeOffset, dst = image.paletteOffset;
    if (!dst) return src ? 0 : 2u * image.width;
    if (!src || unsigned(image.width) > dst || unsigned(image.baseZ) >= dst) return 0;
    // SM5 uses uint arithmetic. Bound the last numerator and its byte span
    // before dispatch, even if a huge logical image was clipped to a few pixels.
    const auto last = std::uint64_t(image.width - 1) * src + unsigned(image.baseZ);
    if (last > UINT32_MAX) return 0;
    const auto count = last / dst + 1;
    return count <= UINT32_MAX / 2 ? unsigned(count * 2) : 0;
}

struct SpriteRasterRow {
    static constexpr unsigned FlatDepth = 0xffffffffu;

    unsigned rleOffset; // Byte offset for SHP RLE, a TMP span, or a light/text mask.
    unsigned rleSize;
    unsigned depthOffset;
    // Terrain takes Z from the command. A mixed TMP uses this otherwise
    // idle word for the first water bit of a span, including horizontal clips.
    int baseZ = 0;
    unsigned Water_Bit() const { return static_cast<unsigned>(~baseZ); }
    void Bind_Water(unsigned bit) { baseZ = ~static_cast<int>(bit); }
    // Source clip or glyph bit. On a materialized TMP only, a negative
    // value encodes ~wordOffset to the CPU sun receivers for this span.
    int leadSkip = 0;
    // TMP span, Warp phase, Z cut, or byte extent of an ordered live-header
    // stream. In the latter case rleOffset and pixelCount name the first
    // mutable header and rleSize bounds the tokens consumed by a single row.
    // HudImage uses a relative byte offset to an optional opaque BGRA8 row (0 means 565 only).
    unsigned firstColumn = 0;
    unsigned pixelCount = 0; // TMP or raw index count, or biased ordered input address.

    constexpr void Bind_Live_Bytes(unsigned relative)
    {
        pixelCount = SpriteRasterCommand::AliasOrigin + relative;
    }
    constexpr unsigned Live_Offset() const { return pixelCount - SpriteRasterCommand::AliasOrigin; }
    // A warp stores its phase in firstColumn, never a mutable header.
    constexpr unsigned Header_Bytes(SceneRasterMode mode) const { return Is_Warp(mode) ? 0 : firstColumn; }
    constexpr bool Header_Fits(SceneRasterMode mode, unsigned cursor) const
    {
        const auto bytes = Header_Bytes(mode);
        return cursor <= bytes && bytes - cursor >= 2 && rleSize <= bytes - cursor - 2;
    }
};

// A cropped ordered command still starts decoding at its original first
// row. voxelX tags a word offset to this header and two words per discarded
// pixel (Z/RGB565 and alpha). Only the retained rectangle writes the scene.
struct OrderedRleCrop {
    // Match the retained byte stream. Hidden pixels use two words each,
    // including the temporary replay color in the spare bits of alpha.
    static constexpr unsigned StreamWords = 1u << 21;
    unsigned pitch, width, left, top;

    unsigned Hidden(const SpriteRasterCommand& cmd) const
    {
        return top * width + cmd.height * (width - cmd.width);
    }
    bool Visible(unsigned x, unsigned y, unsigned kept) const
    {
        return y >= top && x - left < kept;
    }
    unsigned Slot(unsigned x, unsigned y, unsigned kept) const
    {
        const unsigned preceding = y < top ? 0 : (y - top + unsigned(x >= left)) * kept;
        return y * width + x - preceding;
    }
};
static_assert(sizeof(OrderedRleCrop) == 16);

// MaskedLine shares one slope row across all blocks (firstColumn = minor,
// pixelCount = major). The command's unused shadeOffset, paletteOffset and
// baseZ carry the 16 dash bits, flags and initial Bresenham remainder.
struct MaskedLineFlags {
    static constexpr unsigned Steep = 1;
    static constexpr unsigned Up = 2;
    static constexpr unsigned OnZero = 4;
};

struct NativeSceneChanges {
    // A nonzero revision identifies immutable plane contents across submissions to
    // one raster, including source changes. Zero uploads all three planes.
    std::uint64_t revision{};
    std::uint64_t previousRevision{};
    // Half-open scene rectangles covering every change since previousRevision.
    // An empty rectangle means the plane is unchanged. Zero previousRevision
    // requests a full upload for a new revision.
    ScenePlaneDamage color;
    ScenePlaneDamage depth;
    ScenePlaneDamage alpha;
    ScenePlaneScroll scroll{}; // Apply before damage only on an exact revision match.
};

// A nonzero id identifies one append-only background stream. The counts
// exclude transient foreground and HUD data appended after the tile copy.
struct TerrainStreamPrefix {
    std::uint64_t id{};
    unsigned rows{}, words{}, tables{};
    // Panning can move commands without changing any of the above data.
    // Only this separately versioned leading range is immutable. A new
    // commandId is required before changing or replacing any retained slot.
    unsigned commands{};
    std::uint64_t commandId{};
    // Separately verified snapshot up to (but excluding) the appended HUD.
    // An identical id promises the same extent and all bytes at those indices.
    std::uint64_t rowSnapshotId{}, previousRowSnapshotId{};
    unsigned snapshotRows{}, matchingRows{};
    // A publication can prove both world lookup tables identical up to the
    // HUD boundary. This never extends the append-only terrain itself.
    std::uint64_t tableSnapshotId{};
    unsigned snapshotTables{};
};

// A deferred alpha plane can rebuild its view on the actual rendering device.
// The view must cover the entire scene, in logical pixel order (no ring offset).
struct NativeAlphaSource {
    virtual ID3D11ShaderResourceView* Resolve(ID3D11Device& device, ID3D11DeviceContext& context,
        unsigned width, unsigned height) noexcept = 0;

protected:
    ~NativeAlphaSource() = default;
};

// Borrowed through Render. Color uses byte pitch. Nonempty depth and alpha
// spans are contiguous 16-bit planes. Empty native depth denotes all 0xffff
// and cannot accompany a nonempty depthContent rectangle. With no alphaSource,
// empty native alpha denotes the neutral value 127.
struct NativeScenePlanes {
    const void* color{};
    std::size_t pitch{};
    std::span<const unsigned short> depth;
    std::span<const unsigned short> alpha;
    NativeSceneChanges changes{};
    NativeAlphaSource* alphaSource{}; // Mutually exclusive with the CPU alpha span.
    // Optional bound on all non-0xffff samples in the complete depth snapshot.
    // Unlike damage this describes the current scene even after missed frames.
    std::optional<ScenePlaneRect> depthContent{};
    // Candidate for a uniform RGB565 fill on a full upload. The borrowed
    // pixels are authoritative, including writes made after publication.
    ScenePlaneRect world{};
    TerrainStreamPrefix terrain{};
    // RGB565 already drawn in the previous completed output. A retained
    // command bar never substitutes for this frame's depth or lighting.
    ScenePlaneRect keepColor{};
    // During resume the uncovered footer still belongs to the pause page.
    // Borrow its full, tightly packed RGB565 image only through Render.
    // The color damage includes changes to this placement and its contents.
    const unsigned short* pausePixels{};
    ScenePlaneRect pauseArea{};
};

struct ChronoView {
    ID3D11ShaderResourceView* source{}; // Packed color/depth, top down at the source width.
    std::span<const float> sine; // The engine's immutable 10240-entry table, uploaded once per device.
    unsigned width{}, height{};
    ID3D11ShaderResourceView* rgb888{}; // Optional matching frozen BGRA8 pixels, never the live output.
};

struct SpriteRasterInput {
    unsigned width;
    unsigned height;
    std::span<const unsigned> pixels; // RGB565 in the low half, depth in the high half.
    std::span<const unsigned> alpha; // Required by lit sprites, terrain and voxels.
    std::span<const SpriteRasterCommand> commands;
    std::span<const SpriteRasterRow> rows;
    std::span<const unsigned> bytes; // Packed SHP, TMP, depth samples and spotlight masks addressed by byte offset.
    std::span<const unsigned> tables; // Lit sprites and TMP use shade[alpha] and palette[index | shade].
    std::span<const VoxelProjectionInput> voxels{};
    NativeScenePlanes planes{}; // Alternative to packed pixels and 32-bit alpha.
    const RadarMap* radar{}; // Borrowed from the immutable sidebar placement.
    ChronoView chrono{};
    WaterView water{};
    const RenderSubmission* render{}; // Optional. Borrowed only through Render.
    RasterBins::Preparation* stagedBins{}; // Optional one-attempt detached CPU layout.
};

enum class RasterFailure : unsigned {
    None, UnsupportedDevice, InvalidInput, ContextMismatch, Initialization,
    MissingOutput, Shader, Chrono, Inputs, WarpSnapshot, Radar, Projection,
    Alpha, Restore, DeviceRemoved, Allocation
};

class Dx11SpriteRaster {
public:
    Dx11SpriteRaster();
    ~Dx11SpriteRaster();

    bool Can_Stage_Bins(unsigned width, unsigned height, std::size_t commands, std::size_t rows) const noexcept;

    // The returned view borrows the color/depth buffer until the next Render call.
    // Rendering and consuming the view belong to the same immediate context.
    ID3D11ShaderResourceView* Render(ID3D11Device& device, ID3D11DeviceContext& context,
        const SpriteRasterInput& input);
    ID3D11ShaderResourceView* Render_Checked(ID3D11Device& device, ID3D11DeviceContext& context,
        const SpriteRasterInput& input, RasterFailure& failure, ColorOutput888* colors = nullptr,
        const BloomSettings* bloom = nullptr);
    // Optional display-only replacement. The native color/depth view is
    // still authoritative for retained copies, replay and transitions.
    ID3D11ShaderResourceView* Extension_View() const noexcept;
    ID3D11ShaderResourceView* Extension_High_View() const noexcept;
    // Structured uint2, packed RGBA16F (linear light and HUD occlusion).
    ID3D11ShaderResourceView* Emission_View() const noexcept;
    ScenePlaneRect Emission_Bounds() const noexcept;
    // Terrain tags and reflected rows are published independently per scene.
    ID3D11ShaderResourceView* Water_View() const noexcept;
    bool Has_Waves() const noexcept;
    ID3D11ShaderResourceView* Reflection_View() const noexcept;
    ID3D11ShaderResourceView* Bloom_Visibility_View() const noexcept;

private:
    struct State;
    std::unique_ptr<State> state;
};

} // namespace YR::Display
