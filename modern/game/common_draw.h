// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/common_scenario.h"
#include "tactical.h"
#include "surface.h"
#include "draw.h"
#include "dialog.h"
#include "shapeset.h"

namespace YR::Common {
inline bool Project(Tactical* camera, const Coord& world, Point2D& pixel) {
    return Detail::OnThread() && camera && camera->Coord_To_Pixel(world, pixel);
}

// Borrow the current pass. Keep the original window origin for SHAPE_WIN_REL.
class LocalCanvas {
    Detail::PresentationScope scope;
    Surface* target;
    Rect clip;
public:
    LocalCanvas(Surface* surface, Rect window)
        : target(Detail::OnThread() && window.Is_Valid() ? surface : nullptr), clip(window) {}

    bool Fill(Rect box, int color) const {
        return Detail::OnThread() && target && box.Is_Valid() && target->Fill_Rect(clip, box, color);
    }
    bool Text(const wchar_t* label, Point2D at, unsigned color, TextPrintType style) const {
        if (!Detail::OnThread() || !target || !label || !*label) return false;
        Simple_Text_Print_Wide(label, target, &clip, &at, color, 0, style, 1);
        return true;
    }
    bool Image(ConvertClass* palette, const ShapeSet* shape, int frame, Point2D at,
               ShapeFlags_Type flags = SHAPE_NORMAL, int height = 0) const {
        if (!Detail::OnThread() || !target || !palette || !shape || frame < 0 || frame >= shape->Get_Count()) return false;
        Draw_Shape(*target, *palette, shape, frame, at, clip, flags, nullptr, height);
        return true;
    }
};
}
