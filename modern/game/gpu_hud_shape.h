// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "display/dx11_sprite_raster.h"
#include "display/rle_blend.h"
#include "display/scene_color.h"
#include "palette_bank.h"
#include <cstring>
#include <vector>
#include "ares_pcx_colors.h"
#include "convert.h"
#include "dsurface.h"
#include "msanim.h"
#include "xsurface.h"

#include <algorithm>
#include <optional>
#include <span>

class ShapeButtonClass;

namespace YR::Display {

// The legacy Union includes a spare pixel on growing edges. HUD copies use
// half-open extents, including the very last row/column of the surface.
inline Rect Hud_Union(Rect a, Rect b)
{
    if (!a.Is_Valid()) return b;
    if (!b.Is_Valid()) return a;
    const int x = (std::min)(a.X, b.X), y = (std::min)(a.Y, b.Y);
    return {x, y, (std::max)(a.X + a.Width, b.X + b.Width) - x,
        (std::max)(a.Y + a.Height, b.Y + b.Height) - y};
}

// Modern immutable HUD palette companion. No legacy object/command layout
// changes. Normal 565 play allocates nothing; active RGB888 capture copies
// one 256-entry row while the existing legacy palette is being captured.
struct HudPalette888 {
    std::vector<BGRA8> pixels;
    const unsigned short* lastKey{}; // Comparison only; never dereferenced.
    std::uint64_t lastRevision{};

    static PaletteBank888::View Lookup(const unsigned short* legacy)
    {
        auto* bank = PaletteBank888::Active();
        return bank && legacy ? bank->Lookup(legacy, 256) : PaletteBank888::View{};
    }
    bool Same_Last(const unsigned short* legacy, PaletteBank888::View view)
    {
        if (view.pixels.size() != 256) return view.pixels.empty() && lastRevision == 0;
        if (pixels.size() < 256) return false;
        if (lastKey == legacy && lastRevision == view.revision) return true;
        // Already necessary to compare a 256-entry legacy row. Only a new
        // provenance/revision needs the matching full-color equality check.
        const bool same = std::memcmp(pixels.data()+pixels.size()-256,view.pixels.data(),256*sizeof(BGRA8)) == 0;
        if (same) { lastKey=legacy; lastRevision=view.revision; }
        return same;
    }
    bool Matches_Row(unsigned offset,const unsigned short* legacy) const
    {
        if (!PaletteBank888::Active()) return true;
        const auto view = Lookup(legacy);
        if (pixels.empty()) return view.pixels.empty();
        if (offset > pixels.size() || pixels.size()-offset < 256) return false;
        if (view.pixels.size() == 256) {
            if (offset+256 == pixels.size() && lastKey == legacy && lastRevision == view.revision) return true;
            return std::memcmp(pixels.data()+offset,view.pixels.data(),256*sizeof(BGRA8)) == 0;
        }
        // A retained button already compares its exact 256 legacy colors.
        // Missing provenance still needs this bounded full-color comparison,
        // otherwise a previously captured source row could remain stale.
        for (unsigned i=0;i<256;++i)
            if (pixels[offset+i].word != BGRA8::Pack(RGB8::Display565(legacy[i])).word) return false;
        return true;
    }
    void Append(const unsigned short* legacy, PaletteBank888::View view)
    {
        if (view.pixels.empty() && !PaletteBank888::Active() && pixels.empty()) return;
        const auto first = pixels.size();
        pixels.resize(first+256);
        if (view.pixels.size() == 256) std::memcpy(pixels.data()+first,view.pixels.data(),256*sizeof(BGRA8));
        else {
            // Unknown/old HUD assets retain their original displayed colors;
            // generate this fallback only when a new palette is appended.
            for (unsigned i = 0; i < 256; ++i) pixels[first+i] = BGRA8::Pack(RGB8::Display565(legacy[i]));
        }
        lastKey = legacy;
        lastRevision = view.pixels.size() == 256 ? view.revision : 0;
    }
    void Trim(std::size_t entries)
    {
        if (entries < pixels.size()) pixels.resize(entries);
        lastKey = nullptr;
        lastRevision = pixels.empty() ? 0 : ~std::uint64_t{};
    }
    void Clear() { pixels.clear(); lastKey=nullptr; lastRevision=0; }
    bool Same(const HudPalette888& other) const
    {
        return pixels.size() == other.pixels.size() && (pixels.empty() ||
            std::memcmp(pixels.data(),other.pixels.data(),pixels.size()*sizeof(BGRA8)) == 0);
    }
    template<class T> void Complete(const std::vector<T>& legacy)
    {
        if (!PaletteBank888::Active() && pixels.empty()) return;
        const auto first = pixels.size();
        if (first >= legacy.size()) return;
        pixels.resize(legacy.size());
        // Only an older, pre-opt-in HUD prefix needs promotion. Normal
        // captures already have parallel lengths and do no extra traversal.
        for (auto i = first; i < legacy.size(); ++i)
            pixels[i] = BGRA8::Pack(RGB8::Display565(static_cast<unsigned short>(legacy[i])));
        lastKey=nullptr; lastRevision=0;
    }
};

struct HudShapeDraw {
    Rect dest;
    const unsigned char* pixels;
    const unsigned short* palette;
    int sourceStride;
    int topSkip;
    int leadSkip;
    SceneRasterMode mode;
    unsigned tint;
    // Borrowed only until the enclosing append has copied the visible rows.
    ::AresUI::PictureColorsView image888{};
};

// The low stream remains addressable by the CPU replay and determines both
// transparency and sampling phase. Relocate both halves together by storing
// the second row's relative byte offset in the otherwise unused image field.
template<class StoreBytes>
SpriteRasterRow Store_Hud_Image_Row(const unsigned char* pixels, unsigned bytes, const BGRA8* high,
    StoreBytes& store)
{
    const auto packed = store(pixels, bytes);
    SpriteRasterRow row{packed, bytes, SpriteRasterRow::FlatDepth};
    if (high) row.firstColumn = store(reinterpret_cast<const unsigned char*>(high), bytes * 2u) - packed;
    return row;
}

// This describes the default color-only Draw_Shape call (no remap, Z shape,
// world lighting, or color tint). Like Draw_Shape, the point is relative to
// the intersection of the supplied window and the surface.
inline std::optional<HudShapeDraw> Describe_Hud_Shape(const Surface& surface, const ConvertClass& convert,
    const ShapeSet* shapefile, int frame, Point2D point, const Rect& window, ShapeFlags_Type flags)
{
    constexpr unsigned supported = SHAPE_WIN_REL | SHAPE_CENTER | SHAPE_DARKEN | SHAPE_TRANSLUCENT75;
    if (!shapefile || (static_cast<unsigned>(flags) & ~supported) ||
        surface.Bytes_Per_Pixel() != 2 || convert.Bytes_Per_Pixel() != 2 ||
        DSurface::Get_Primary_Color_Mode() != COLORMODE_565) return {};

    const auto surfaceBounds = surface.Get_Rect();
    const auto bounds = Intersect(window, surfaceBounds);
    if (!bounds.Is_Valid()) return {};

    auto* shape = reinterpret_cast<const SHPStruct*>(shapefile);
    if (shape->Flags == -1) {
        auto& reference = static_cast<const SHPReference&>(*shape);
        if (!reference.Loaded) return {}; // Let Draw_Shape load the reference through its normal path.
        shape = reference.Data;
    }
    if (!shape || frame < 0 || frame >= shape->Get_Count()) return {};

    const bool compressed = shape->HasCompression(frame);
    const auto blend = flags & SHAPE_TRANSLUCENT75;
    if (blend == SHAPE_TRANSLUCENT25) return {};
    const bool darken = (flags & SHAPE_DARKEN) && !blend;
    auto mode = compressed ? SceneRasterMode::LitSprite : SceneRasterMode::IndexedSprite;
    if (blend) mode = blend == SHAPE_TRANSLUCENT75 ? SceneRasterMode::Blend75 : SceneRasterMode::Blend50;
    if (darken) mode = SceneRasterMode::ShadowSprite;
    const auto* pixels = shape->GetPixels(frame);
    const auto* palette = static_cast<const unsigned short*>(convert.Get_Translate_Table());
    if (!pixels || (!darken && !palette)) return {};

    if (flags & SHAPE_CENTER) point -= Point2D(shape->Get_Width() / 2, shape->Get_Height() / 2);
    const auto frameBounds = shape->GetFrameBounds(frame);
    const Rect image(0, 0, frameBounds.Width, frameBounds.Height);
    const auto origin = point + frameBounds.Top_Left();
    Rect dest(origin.X, origin.Y, image.Width, image.Height);
    Rect src = image;
    if (!XSurface::Clip_Software_Copy(dest, bounds, surfaceBounds, src, image, image)) return {};
    dest = dest + bounds.Top_Left();
    const auto tint = blend == SHAPE_TRANSLUCENT75 ? static_cast<unsigned>(DSurface::Get_Quarterbright_Mask()) :
        blend || darken ? static_cast<unsigned>(DSurface::Get_Halfbright_Mask()) : 0u;
    if (!compressed) {
        pixels += static_cast<std::size_t>(src.Y) * image.Width + src.X;
        return HudShapeDraw{dest, pixels, darken ? nullptr : palette, image.Width, 0, 0, mode, tint};
    }
    return HudShapeDraw{dest, pixels, darken ? nullptr : palette, 0, src.Y, src.X, mode,
                        blend ? RleBlendMask(tint) : tint};
}

// The caller owns packet storage, palette deduplication and rollback on a
// rejected append. Unlit SHPs use NoShade or an all-zero 256-entry table.
// Signed depth -1 passes any RGB565 scene depth without changing it.
template<class StoreBytes, class AppendRow>
bool Append_Hud_Shape_Rows(const HudShapeDraw& draw, StoreBytes storeBytes, AppendRow appendRow)
{
    const auto* source = draw.pixels;
    if (draw.mode == SceneRasterMode::HudShade || draw.mode == SceneRasterMode::Solid) {
        appendRow(SpriteRasterRow{0, 0, SpriteRasterRow::FlatDepth});
        return true;
    }
    for (int y = -draw.topSkip; y < draw.dest.Height; ++y) {
        if (draw.sourceStride) {
            auto width = static_cast<unsigned>(draw.dest.Width);
            if (draw.mode == SceneRasterMode::HudImage) {
                const auto* high = draw.image888.pixels
                    ? draw.image888.pixels + std::size_t(y) * draw.image888.stride : nullptr;
                appendRow(Store_Hud_Image_Row(source, width * 2u, high, storeBytes));
                if (y + 1 < draw.dest.Height) source += draw.sourceStride;
                continue;
            }
            if (draw.mode == SceneRasterMode::GlyphMask) width = (width + draw.leadSkip + 7) / 8;
            const bool raw = draw.mode == SceneRasterMode::ShadowSprite || Is_Blend(draw.mode);
            appendRow(SpriteRasterRow{storeBytes(source, width), width, SpriteRasterRow::FlatDepth,
                -1, draw.leadSkip, 0, raw ? width : 0u});
            if (y + 1 < draw.dest.Height) source += draw.sourceStride;
            continue;
        }
        const unsigned length = source[0] | (static_cast<unsigned>(source[1]) << 8);
        if (length < 3) return false;
        if (y >= 0) {
            const auto size = length - 2;
            appendRow(SpriteRasterRow{storeBytes(source + 2, size), size, SpriteRasterRow::FlatDepth,
                -1, draw.leadSkip});
        }
        source += length;
    }
    return true;
}

inline SpriteRasterCommand Hud_Shape_Command(const HudShapeDraw& draw, unsigned firstRow,
    unsigned shadeOffset, unsigned paletteOffset)
{
    return {draw.dest.X, draw.dest.Y, draw.dest.Width, draw.dest.Height, firstRow, shadeOffset,
        paletteOffset, -1, draw.tint, draw.mode, 0};
}

struct SidebarPipRun {
    int frame;
    int count;
};
bool Try_Replace_Sidebar_Pips(Surface& target, const ConvertClass& convert, const ShapeSet* shape,
    Point2D point, int step, const Rect& window, std::span<const SidebarPipRun> runs);
void Draw_Sidebar_Pips(const ShapeSet* shape, Point2D point, int step, const Rect& window,
    std::span<const SidebarPipRun> runs);
void Begin_Sidebar_Pips(Surface& target);
bool Can_Queue_Sidebar(Surface& target);
// True leaves the current pair intact for per-button validation after peer notifications.
bool Begin_Sidebar_Commands(Surface& target, bool retainPair = false);
bool Try_Retain_Sidebar_Button(Surface& target, const ConvertClass& convert, const ShapeSet* shape,
    int frame, Point2D point, const Rect& window, unsigned slot);
void Draw_Sidebar_Commands(ShapeButtonClass& repair, ShapeButtonClass& sell);
bool Try_Queue_Sidebar_Pip(Surface& target, const ConvertClass& convert, const ShapeSet* shape,
    int frame, Point2D point, const Rect& window);
bool Try_Queue_Sidebar_Button(Surface& target, const ConvertClass& convert, const ShapeSet* shape,
    int frame, Point2D point, const Rect& window);
bool Try_Draw_Sidebar_Radar(Surface& target, const Surface& radar, const Rect& area,
    const Rect& dirty, const Rect& view, unsigned short color);
bool Blit_Sidebar_Hud(Surface& dest, const Rect& destRect, Surface& source, const Rect& sourceRect);
void Hide_Sidebar_Hud();

} // namespace YR::Display
