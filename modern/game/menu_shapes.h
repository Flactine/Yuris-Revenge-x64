// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "display/game_menu.h"
#include "display/menu_paint.h"
#include "convert.h"
#include "msanim.h"

namespace YR::Display {

// SHAPE_WIN_REL, index zero transparent. Copy raw artwork and the active
// conversion table, including lazy MIX references. A reused frame can have
// many destinations in one batch (e.g. the static empty button rows).
struct MenuShapeFrame {
    Rect bounds{};
    unsigned palette{}, indices{}, palette888{};
    bool ready{};

    void Load(MenuPaint& paint, const SHPStruct* shape, ConvertClass* drawer, int frame,
        bool clipTrailingSkip = false)
    {
        if (paint.failed) return;
        if (!shape || !drawer || drawer->Bytes_Per_Pixel() != 2 || !drawer->Get_Translate_Table()) {
            paint.failed = true;
            return;
        }
        if (shape->Flags == -1) {
            auto& reference = const_cast<SHPReference&>(static_cast<const SHPReference&>(*shape));
            if (!reference.Loaded) reference.Load();
            shape = reference.Data;
        }
        if (!shape || frame < 0 || frame >= shape->Get_Count()) {
            paint.failed = true;
            return;
        }
        bounds = shape->GetFrameBounds(frame);
        if (!bounds.Width || !bounds.Height) {
            ready = true;
            return;
        }
        const auto* data = shape->GetPixels(frame);
        if (!data || bounds.Width < 0 || bounds.Width > 4096 || bounds.Height < 0 || bounds.Height > 4096) {
            paint.failed = true;
            return;
        }
        palette = paint.Copy(drawer->Get_Translate_Table(), 512);
        palette888 = paint.CapturePalette(drawer->Get_Translate_Table());
        indices = unsigned(paint.bytes.size());
        const unsigned length = bounds.Width * bounds.Height;
        if (paint.failed || length > MenuPaint::MaxBytes - indices) {
            paint.failed = true;
            return;
        }
        if (shape->HasCompression(frame)) {
            paint.bytes.resize(indices + length);
            if (!Decode_Menu_Shp_Rows(data, bounds.Width, bounds.Height, paint.bytes.data() + indices, clipTrailingSkip)) {
                paint.failed = true;
                return;
            }
        } else paint.Copy(data, length);
        ready = true;
    }

    void Draw(MenuPaint& paint, Point2D at, RECT clip) const
    {
        if (!ready || paint.failed) return;
        const LONG x = at.X + bounds.X, y = at.Y + bounds.Y;
        const RECT source{x, y, x + bounds.Width, y + bounds.Height};
        RECT dst{};
        if (!IntersectRect(&dst, &source, &clip)) return;
        const unsigned offset = indices + (dst.top - y) * bounds.Width + (dst.left - x);
        paint.Append({dst, 8, offset, unsigned(bounds.Width), offset - palette, palette888});
    }
};

inline void Menu_Shape(MenuPaint& paint, const SHPStruct* shape, ConvertClass* drawer,
    int frame, Point2D at, RECT clip)
{
    MenuShapeFrame art;
    art.Load(paint, shape, drawer, frame);
    art.Draw(paint, at, clip);
}

struct MenuBackdrop {
    ConvertClass *shell, *side, *button, *screen;
    const SHPStruct *top, *panel, *empty, *foot, *lower, *main;
    Rect title, panelRow, buttonRow, bottom, strip, background;
    int rows;
    bool emptyRows;

    // The campaign screen keeps frame zero of the transition under the
    // independent 0x72b animation. Only that foreground panel changes.
    void Build_Campaign(MenuPaint& paint, SIZE size, const SHPStruct* transition) const
    {
        Build(paint, size);
        Point2D at = background.Top_Left();
        if (size.cx >= 800) at.X += 80;
        Menu_Shape(paint, transition, screen, 0, at, {0, 0, size.cx, size.cy});
    }

    // After the co-op slide the two extra shell pieces use fixed frames
    // and the full window clip, just like FUN_0072E8C0 and FUN_0072E860.
    void Build_Coop(MenuPaint& paint, SIZE size, const SHPStruct* rail, Point2D at) const
    {
        Build(paint, size);
        const RECT clip{0, 0, size.cx, size.cy};
        Menu_Shape(paint, top, shell, 1, title.Top_Left(), clip);
        // SDMPBTN.SHP pads its last transparent run past the frame edge.
        MenuShapeFrame panelArt;
        panelArt.Load(paint, rail, shell, 0, true);
        panelArt.Draw(paint, at, clip);
    }

    void Build(MenuPaint& paint, SIZE size, RECT scoreShade = {}) const
    {
        if (rows <= 0 || rows > 32) {
            paint.failed = true;
            return;
        }
        const RECT clip{0, 0, size.cx > 800 ? 800 + (size.cx - 800) / 2 : size.cx,
            size.cy > 600 ? 600 + (size.cy - 600) / 2 : size.cy};
        paint.Fill({0, 0, size.cx, size.cy}, 0);
        Menu_Shape(paint, top, shell, 0, title.Top_Left(), clip);
        auto repeat = [&](const SHPStruct* image, ConvertClass* drawer, int index, const Rect& row) {
            MenuShapeFrame frame;
            frame.Load(paint, image, drawer, index);
            // The source is shared, but every row has a distinct target.
            // Rebuild only on dialog creation, layout or device changes.
            for (int i = 0; i < rows; ++i) frame.Draw(paint, {row.X, row.Y + i * row.Height}, clip);
        };
        repeat(panel, side, 0, panelRow);
        if (emptyRows) repeat(empty, button, 10, buttonRow);
        Menu_Shape(paint, foot, shell, 0, bottom.Top_Left(), clip);
        Menu_Shape(paint, lower, shell, 0, strip.Top_Left(), clip);
        Menu_Shape(paint, main, screen, 0, background.Top_Left(), clip);
        if (!IsRectEmpty(&scoreShade)) {
            // Dim the shell below the keyed bars and the typewriter text.
            paint.dim = scoreShade;
            paint.alpha = 0x9f;
        }
    }
};

// The main menu slides only the button rows. Partly transparent phases
// accumulate, including the lead-in steps which are never presented. Each
// distinct SHP frame is decoded once for this transition. Keep at most one
// command per change of phase per row, with no per-frame lookup by HWND.
struct MenuSlide {
    MenuPaint paint;
    MenuShapeFrame frames[17];
    unsigned previous[32]{};

    void Step(const SHPStruct* buttons, ConvertClass* convert, const Rect& row, int count, int active,
        bool exitButton, int exitY, bool reverse, int step, const int* order)
    {
        if (count < 1 || count > 32 || active < 0 || active + int(exitButton) > count) {
            paint.failed = true;
            return;
        }
        const RECT clip{row.X, row.Y, row.X + row.Width, row.Y + row.Height * count};
        // The existing sequence staggers rows at different steps. Each
        // visible row has its own phase. No hidden windows are queried.
        for (int i = 0; i < count; ++i) {
            const bool last = exitButton && i == count - 1;
            const bool empty = !last && i >= active;
            const int phase = step - order[i];
            const int start = empty ? 0 : 1;
            const int frame = phase < 0 ? (reverse ? 10 : start)
                : phase >= 6 ? (reverse ? start : 10)
                : (empty ? 11 : 5) + (reverse ? 5 - phase : phase);
            if (previous[i] == unsigned(frame + 1)) continue;
            auto& art = frames[frame];
            if (!art.ready) art.Load(paint, buttons, convert, frame);
            if (paint.failed || art.bounds.Y < 0 || art.bounds.Y + art.bounds.Height > row.Height
                || (last && exitY != row.Y + i * row.Height)) {
                paint.failed = true;
                return;
            }
            previous[i] = frame + 1;
            art.Draw(paint, {row.X, row.Y + row.Height * i}, clip);
        }
    }
};

} // namespace YR::Display
