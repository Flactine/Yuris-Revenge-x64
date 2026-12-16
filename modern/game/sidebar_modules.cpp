// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "game/sidebar_modules.h"
#include "game/sidebar_scale.h"
#include "rect.h"
#include "geometry.h"
#include "ccfile.h"
#include "dsurface.h"
#include "draw.h"
#include "convert.h"
#include "_convert.h"
#include "sidebar.h"
#include "scenario.h"
#include "shapeset.h"
#include <cstdio>
#include <cstring>
#include <memory>

namespace YR::Display {
namespace {
std::unique_ptr<DSurface> atlas;

bool PaintPiece(DSurface& surface, const SidebarPiece& piece, const char* side)
{
    char path[96];
    std::snprintf(path, sizeof(path), "sidebar_%s_%s.shp", side, piece.name);
    CCFileClass file(path);
    if (!file.Is_Available() || !file.Open(FileClass::READ)) return false;
    const int length = file.Size();
    if (length < 32 || length > 65536) return false;
    auto data = std::make_unique<unsigned char[]>(length);
    if (file.Read(data.get(), length) != length ||
        !ValidSidebarPiece({data.get(), size_t(length)}, piece)) return false;
    Draw_Shape(surface, *SidebarDrawer, reinterpret_cast<const ShapeSet*>(data.get()), 0,
        Point2D(piece.x, piece.y), surface.Get_Rect(), SHAPE_WIN_REL);
    return true;
}

template<size_t N>
bool PaintGroup(DSurface& surface, const SidebarPiece (&pieces)[N], const char* side, const char* alias)
{
    // Only on first use per house. Stop at the first missing part, never
    // search files during a redraw or leave half a custom set on screen.
    for (const auto& piece : pieces)
        if (!PaintPiece(surface, piece, side) && !(alias && PaintPiece(surface, piece, alias))) return false;
    return true;
}

// Keep the native outer corners, but stop before the curved scroll buttons.
// Build one seamless 60x24 tile per house from the metal beside them.
// Reflecting the short samples needs 24 rows of 15 reads, avoiding both
// per-frame pixel work and a stretched strip with visible vertical streaks.
bool NativeSupports(DSurface& surface)
{
    Draw_Shape(surface, *SidebarDrawer, SidebarClass::SidebarBottomShape, 0,
        Point2D(0, 0), Rect(0, 50, 168, 24), SHAPE_WIN_REL);
    auto* data = static_cast<unsigned char*>(surface.Lock());
    if (!data) return false;
    const int stride = surface.Stride();
    auto row = [&](int y) { return reinterpret_cast<unsigned short*>(data + (50 + y) * stride); };
    unsigned short tile[24][60];
    for (int y = 0; y < 24; ++y) {
        const auto* source = row(3 + y * 13 / 24);
        for (int i = 0; i < 15; ++i) {
            unsigned short color = source[23 + i];
            if (!color) color = source[20] ? source[20] : 0x3186;
            const int shade = (color >> 1) & 0x7bef;
            if (y == 0 || y == 23) color = shade;
            else if (y == 1) color = shade + 0x7bef;
            else if (y >= 20 || y == 4) color = shade + ((shade >> 1) & 0x7bef);
            tile[y][i] = tile[y][29-i] = tile[y][30+i] = tile[y][59-i] = color;
        }
    }
    for (int y = 0; y < 24; ++y) {
        auto* pixels = row(y);
        std::memcpy(pixels + 204, pixels + 144, 24 * sizeof(*pixels));
        std::memcpy(pixels + 24, tile[y], sizeof(tile[y]));
        std::memcpy(pixels + 84, tile[y], sizeof(tile[y]));
        std::memcpy(pixels + 144, tile[y], sizeof(tile[y]));
    }
    surface.Unlock();
    return true;
}
} // namespace

void Reset_Sidebar_Modules() noexcept { atlas.reset(); }

DSurface* Sidebar_Module_Atlas(int pitch)
{
    if (atlas) return atlas.get();
    if (!Scen || !SidebarDrawer || !SidebarClass::SidebarMiddleShape || !SidebarClass::SidebarBottomShape)
        return nullptr;
    std::unique_ptr<DSurface> next(DSurface::Create_Memory_Surface(228, 74));
    if (!next) return nullptr;
    const int id = Scen->PlayerSideIndex;
    const char* alias = id == 0 ? "allied" : id == 1 ? "soviet" : id == 2 ? "yuri" : nullptr;
    char side[16];
    std::snprintf(side, sizeof(side), "%d", id);
    const Rect art = next->Get_Rect();
    next->Fill(0);
    if (!PaintGroup(*next, GridPieces, side, alias)) {
        next->Fill_Rect(art, {0, 0, 228, 50}, 0);
        // The second cell has a different outer seam. Move the allowance
        // outside the cells so an interior column never inherits that seam.
        auto slice = [&](int source, int dest, int width) {
            Draw_Shape(*next, *SidebarDrawer, SidebarClass::SidebarMiddleShape, 0,
                Point2D(-source, 0), Rect(dest, 0, width, 50), SHAPE_WIN_REL);
        };
        slice(0, 0, 82);
        slice(22 + pitch, 82, 60);
        slice(142, 142, 26);
    }
    if (!PaintGroup(*next, SupportPieces, side, alias)) {
        next->Fill_Rect(art, {0, 50, 228, 24}, 0);
        if (!NativeSupports(*next)) return nullptr;
    }
    atlas = std::move(next);
    return atlas.get();
}
} // namespace YR::Display
