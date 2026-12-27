// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "display/game_page.h"
#include "convert.h"
#include "msanim.h"
#include "surface.h"
#include "bsurface.h"
#include "ldprgmgr.h"
#include "palette_bank.h"
#include "game/ares_pcx_colors.h"

namespace YR::Display {

// Called once by production RGB888 initialization. Merely including this
// header leaves standalone fixtures free of AresUI/PaletteBank link symbols.
inline void Bind_Ui_Color_Sources888()
{
    uiColors888.palette = [](const void* table,std::size_t entries) -> std::span<const BGRA8> {
        auto* bank=PaletteBank888::Active();
        return bank ? bank->Lookup(table,entries).pixels : std::span<const BGRA8>{};
    };
    uiColors888.image = [](const void* owner, std::size_t pitch, const void* current) -> std::span<const BGRA8> {
        const auto& surface = *static_cast<const Surface*>(owner);
        const auto view = AresUI::BorrowPictureColors(surface, surface.Get_Rect(), current, pitch);
        if (!view.pixels || view.stride != unsigned(surface.Get_Width())) return {};
        return {view.pixels, std::size_t(view.stride) * surface.Get_Height()};
    };
}

inline bool Loading_Page()
{
    return gamePage.size.cx && gamePage.type == PageType::Loading;
}

inline void Page_Box(PageCommands& commands, const Rect& area, unsigned ink,
    PageCommands::Kind kind = PageCommands::Fill)
{
    commands.Box(area.X, area.Y, area.Width, area.Height, ink, kind);
}

inline bool Page_Bitmap(PageCommands& commands, const Rect& dest, Surface& source, unsigned key = 65536)
{
    const int pitch = source.Stride();
    const int w = source.Get_Width(), h = source.Get_Height();
    if (source.Bytes_Per_Pixel() != 2 || w <= 0 || h <= 0 || w > 8192 || h > 8192
        || pitch < 2 * w || pitch > 32768 || pitch % 2) return false;
    const auto* pixels = source.Lock();
    if (!pixels) return false;
    try {
        const auto high = requestRgb888 && uiColors888.image
            ? uiColors888.image(&source, pitch, pixels) : std::span<const BGRA8>{};
        commands.Bitmap(dest.X, dest.Y, dest.Width, dest.Height, pixels, pitch, w, h, key, high);
    } catch (...) { source.Unlock(); throw; }
    source.Unlock();
    return true;
}

inline bool Page_Shape(PageCommands& commands, ConvertClass& drawer, SHPStruct* shape,
    Point2D origin, const Rect& clip, int frame = 0)
{
    if (!shape || clip.Width <= 0 || clip.Height <= 0) return true;
    if (shape->Flags == -1) {
        auto* ref = static_cast<SHPReference*>(shape);
        if (!ref->Loaded) ref->Load();
        shape = ref->Data;
        if (!shape) return true;
    }
    if (drawer.Bytes_Per_Pixel() != 2 || frame < 0 || frame >= shape->Get_Count()) return false;
    const auto src = shape->GetFrameBounds(frame);
    const int x = origin.X + src.X, y = origin.Y + src.Y;
    drawer.Set_Remap(nullptr);
    return commands.Shape(x, y, src.Width, src.Height, clip.X + clip.Width, clip.Y + clip.Height,
        shape->GetPixels(frame), shape->HasCompression(frame), drawer.Get_Translate_Table(), clip.X, clip.Y,
        UiPalette888(drawer.Get_Translate_Table()));
}

inline void Replay_Page(Surface& dest, const PageCommands& commands)
{
    if (auto* pixels = dest.Lock()) {
        commands.Replay(pixels, dest.Stride(), dest.Get_Width(), dest.Get_Height());
        dest.Unlock();
    }
}

// Resume legacy composition at the exact operation that could not be
// recorded. Before the player band starts, the target is ProgressSurface.
inline void Fall_Back_Page(Surface& dest)
{
    auto& capture = *PageCapture::current;
    if (capture.list == &gamePage.overlay) {
        if (Loading_Page() && LoadProgressMgr::Instance && LoadProgressMgr::Instance->ProgressSurface)
            Replay_Page(*LoadProgressMgr::Instance->ProgressSurface, gamePage.background);
        Replay_Page(dest, gamePage.background);
    }
    Replay_Page(dest, *capture.list);
    capture.list = nullptr;
    Close_Game_Page();
}

} // namespace YR::Display
