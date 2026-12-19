// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "game/sidebar_modules.h"
#include "game/sidebar_scale.h"
#include "game/extensions/yard_ui.h"
#include "game/extensions/extension_ui.h"
#include "game/common_draw.h"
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
bool customSupports{};
struct Grip {
    bool loaded{};
    std::unique_ptr<DSurface> surface;
    std::vector<unsigned char> bytes;
} grip;
struct Categories {
    std::unique_ptr<DSurface> buttons;
    std::vector<unsigned char> icons[6], progress[6];
    bool loaded{};
};
Categories categories;

enum class ButtonArt { Category, Progress, Toggle };
bool LoadArt(const char* name, std::vector<unsigned char>& bytes, ButtonArt kind)
{
    CCFileClass file(name);
    if (!file.Is_Available() || !file.Open(FileClass::READ)) return false;
    const int length = file.Size();
    if (length < 32 || length > 65536) return false;
    bytes.resize(length);
    const auto valid = [&]() {
        if (kind == ButtonArt::Toggle) return ValidSidebarToggle(bytes);
        if (bytes[3] || bytes[5] || !ValidSidebarArt(bytes)) return false;
        if (kind == ButtonArt::Progress) return bytes[2] <= 32 && bytes[4] <= 28;
        return bytes[2] == 32 && bytes[4] == 28 && bytes[6] == 5;
    };
    if (file.Read(bytes.data(),length) != length || !valid()) {
        bytes.clear();
        return false;
    }
    return true;
}

void LoadCategories()
{
    static constexpr const char* names[] = {"building","defense","infantry","vehicle","ship","aircraft"};
    const int side = GameExtensions::YardSkin(Scen->PlayerSideIndex);
    const char* alias = side == 0 ? "allied" : side == 1 ? "soviet" : side == 2 ? "yuri" : nullptr;
    // Six fixed optional buttons and clocks, loaded just once per active skin.
    for (int i=0; i<6; ++i) {
        char filename[96];
        std::snprintf(filename,sizeof filename,"sidebar/%d/categories/%s.shp",side,names[i]);
        if (!LoadArt(filename,categories.icons[i],ButtonArt::Category)) {
            std::snprintf(filename,sizeof filename,"sidebar_%d_category_%s_button.shp",side,names[i]);
            if (!LoadArt(filename,categories.icons[i],ButtonArt::Category) && alias) {
                std::snprintf(filename,sizeof filename,"sidebar_%s_category_%s_button.shp",alias,names[i]);
                LoadArt(filename,categories.icons[i],ButtonArt::Category);
            }
        }
        if (GameExtensions::Yard::Layout().progress) {
            std::snprintf(filename,sizeof filename,"tab%02dpp.shp",i);
            LoadArt(filename,categories.progress[i],ButtonArt::Progress);
        }
    }
    categories.loaded = true;
}

bool PaintFile(DSurface& surface, const SidebarPiece& piece, const char* path)
{
    CCFileClass file(path);
    if (!file.Is_Available() || !file.Open(FileClass::READ)) return false;
    const int length = file.Size();
    if (length < 32 || length > 65536) return false;
    auto data = std::make_unique<unsigned char[]>(length);
    if (file.Read(data.get(), length) != length ||
        !ValidSidebarPiece({data.get(), size_t(length)}, piece)) return false;
    Draw_Shape(surface, *GameExtensions::Yard::PanelPalette(), reinterpret_cast<const ShapeSet*>(data.get()), 0,
        Point2D(piece.x, piece.y), surface.Get_Rect(), SHAPE_WIN_REL);
    return true;
}

bool PaintPiece(DSurface& surface, const SidebarPiece& piece, const char* side)
{
    char path[96];
    if (GameExtensions::Yard::Layout().enabled) {
        const bool grid = std::strncmp(piece.name,"grid_",5) == 0;
        std::snprintf(path,sizeof path,"sidebar/%s/%s/%s.shp",side,grid ? "grid" : "support",piece.name+(grid ? 5 : 8));
        if (PaintFile(surface,piece,path)) return true;
    }
    std::snprintf(path,sizeof path,"sidebar_%s_%s.shp",side,piece.name);
    return PaintFile(surface,piece,path);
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
    Draw_Shape(surface, *GameExtensions::Yard::PanelPalette(), GameExtensions::Yard::PanelShape(SidebarClass::SidebarBottomShape), 0,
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

void Reset_Sidebar_Modules() noexcept { atlas.reset(); categories = {}; grip = {}; customSupports = false; }

bool Draw_Sidebar_Grip(DSurface& dst, bool pressed)
{
    if (!Scen || !SidebarDrawer || !GameExtensions::Yard::Layout().overlay) return false;
    if (!grip.loaded) {
        grip.loaded = true;
        const int side = GameExtensions::YardSkin(Scen->PlayerSideIndex);
        const char* alias = side == 0 ? "allied" : side == 1 ? "soviet" : side == 2 ? "yuri" : nullptr;
        char name[96];
        std::snprintf(name,sizeof name,"sidebar/%d/controls/toggle.shp",side);
        if (!LoadArt(name,grip.bytes,ButtonArt::Toggle)) {
            std::snprintf(name,sizeof name,"sidebar_%d_toggle.shp",side);
            if (!LoadArt(name,grip.bytes,ButtonArt::Toggle) && alias) {
                std::snprintf(name,sizeof name,"sidebar_%s_toggle.shp",alias);
                LoadArt(name,grip.bytes,ButtonArt::Toggle);
            }
        }
        if (!grip.bytes.empty()) grip.surface.reset(DSurface::Create_Memory_Surface(48,20));
    }
    if (!grip.surface) return false;
    const auto rect = grip.surface->Get_Rect();
    grip.surface->Fill(0x1063);
    Draw_Shape(*grip.surface,*GameExtensions::Yard::PanelPalette(),
        reinterpret_cast<const ShapeSet*>(grip.bytes.data()),pressed ? 3 : 2,Point2D(0,0),rect,SHAPE_WIN_REL);
    return dst.Blit_From({0,0,Sidebar_To_Screen(48),Sidebar_To_Screen(20)},*grip.surface,rect,false,true);
}

bool Sidebar_Custom_Supports(int pitch)
{
    return Sidebar_Module_Atlas(pitch) && customSupports;
}

bool Draw_Sidebar_Categories(DSurface& dst, const BuildGrid& grid, int y)
{
    if (!Scen || !grid.six || !SidebarDrawer || grid.width < 6 || grid.header < 1) return false;
    if (!categories.loaded) LoadCategories();
    if (!categories.buttons) categories.buttons.reset(DSurface::Create_Memory_Surface(192,28));
    if (!categories.buttons) return false;
    auto& target = *categories.buttons;
    const auto& layout = GameExtensions::Yard::Layout();
    auto* colors = GameExtensions::Yard::PanelPalette();
    const auto clip = target.Get_Rect();
    YR::Common::LocalCanvas canvas(&target,clip);
    // All six cells are visible. Draw only on grid changes, never while idle.
    for (int i=0; i<6; ++i) {
        const int x = 32*i;
        const bool available = (grid.available & (1u<<i)) != 0;
        const int frame = !available ? 2 : i == grid.category ? 1 : 0;
        const Rect box(x,0,32,28);
        canvas.Fill(box,frame == 1 ? 0x346b : 0x2126);
        if (!categories.icons[i].empty()) {
            const auto* shape = reinterpret_cast<const ShapeSet*>(categories.icons[i].data());
            canvas.Image(colors,shape,frame,Point2D(x,0));
        } else {
            static const wchar_t* labels[] = {L"B",L"D",L"I",L"V",L"S",L"A"};
            target.Draw_Rect(box,frame == 1 ? 0xff80 : 0x9536);
            canvas.Text(labels[i],Point2D(x+16,7),available ? 0xffff : 0x73ae,TextPrintType(0x142));
        }
        const auto& bytes = categories.progress[i >= 4 && categories.progress[i].empty() ? 3 : i];
        if (grid.stages[i] >= 0 && !bytes.empty()) {
            const auto* shape = reinterpret_cast<const ShapeSet*>(bytes.data());
            canvas.Image(colors,shape,grid.stages[i]*(shape->Get_Count()-1)/54,
                Point2D(x+(32-shape->Get_Width())/2+layout.progressX,28-shape->Get_Height()+layout.progressY));
        }
    }
    return dst.Blit_From({0,y,grid.width,grid.header},target,clip,false,true);
}

DSurface* Sidebar_Module_Atlas(int pitch)
{
    if (atlas) return atlas.get();
    if (!Scen || !SidebarDrawer || !SidebarClass::SidebarMiddleShape || !SidebarClass::SidebarBottomShape)
        return nullptr;
    std::unique_ptr<DSurface> next(DSurface::Create_Memory_Surface(228, 74));
    if (!next) return nullptr;
    const int id = GameExtensions::YardSkin(Scen->PlayerSideIndex);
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
            Draw_Shape(*next, *GameExtensions::Yard::PanelPalette(), GameExtensions::Yard::PanelShape(SidebarClass::SidebarMiddleShape), 0,
                Point2D(-source, 0), Rect(dest, 0, width, 50), SHAPE_WIN_REL);
        };
        slice(0, 0, 82);
        slice(22 + pitch, 82, 60);
        slice(142, 142, 26);
    }
    customSupports = PaintGroup(*next, SupportPieces, side, alias);
    if (!customSupports) {
        next->Fill_Rect(art, {0, 50, 228, 24}, 0);
        if (!NativeSupports(*next)) return nullptr;
    }
    atlas = std::move(next);
    return atlas.get();
}
} // namespace YR::Display
