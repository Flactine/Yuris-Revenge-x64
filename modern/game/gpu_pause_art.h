// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "game/gpu_page_art.h"
#include "game/coop_briefing.h"
#include "game/pause_footer.h"
#include "display/menu_paint.h"
#include "draw.h"
#include "resource_ids.h"
#include "windlg.h"

class BitFont;

namespace YR::Display {

inline bool Pause_Dialog(int id)
{
    return id == IDD_OPT_CTRL_SP || id == IDD_OPT_CTRL_MP || id == IDD_MISSION_ABORT
        || id == IDD_MISSION_LOAD || id == IDD_MISSION_SAVE || id == IDD_MISSION_DELETE;
}

inline bool Confirmation_Dialog(int id)
{
    return id == IDD_MSGBOX_1 || id == IDD_MSGBOX_3 || id == IDD_MSGBOX_3_SMALL
        || id == 252 || id == 269 || id == 288 || id == 289 || id == 294;
}

// These IDs are meaningful only on the matching in-game dialog.
inline PanelSlot Pause_Label_Slot(int type, int id)
{
    if (Confirmation_Dialog(type)) return id == IDC_MSGBOX_TEXT ? PanelSlot::PauseCaption : PanelSlot::Count;
    if (!Pause_Dialog(type)) return PanelSlot::Count;
    if (id == 1685) return PanelSlot::PauseHelp;
    if (type == IDD_MISSION_ABORT) return id == -1 ? PanelSlot::PauseCaption : PanelSlot::Count;
    if (id == 1684) return PanelSlot::PauseTitle;
    if (id == 1036 && (type == IDD_MISSION_LOAD || type == IDD_MISSION_SAVE || type == IDD_MISSION_DELETE))
        return PanelSlot::PauseCaption;
    return PanelSlot::Count;
}

void Bind_Pause_Labels(HWND dialog, int type);

inline int Pause_List_ID(int type)
{
    if (type == IDD_MISSION_SAVE) return IDC_MISSION_SAVE_LIST;
    if (type == IDD_MISSION_LOAD) return IDC_MISSION_LOAD_LIST;
    if (type == IDD_MISSION_DELETE) return IDC_MISSION_DELETE_LIST;
    return 0;
}

void Include_Pause_Scrollbar(HWND window, int id, PauseControls& controls);

struct PauseCell {
    const wchar_t* text;
    unsigned color;
};

// Same three columns as LoadOptionsClass::OD_SUBCLASSED. A populated row
// is the unit of work. No save files or off-screen rows are queried.
class PauseRows {
public:
    inline static constexpr int X[]{2, 255, 315};
    inline static constexpr int Width[]{249, 56, 0};

    template<class Read>
    static bool Record(PageCommands& list, Surface& surface, BitFont& font, RECT field,
        int height, int first, int count, unsigned selection, Read read)
    {
        const int width = field.right - field.left;
        if (width <= X[2] || height <= 0 || first < 0 || first > count || IsRectEmpty(&field)) return false;
        const int visible = (std::min)(count - first, int(field.bottom - field.top) / height);
        PageCapture capture(&surface, &list);
        // Each visible row has independent strings and selection state. Read
        // exactly those full rows once per invalidated list, never on present.
        for (int i = 0; i < visible; ++i) {
            PauseCell cells[3]{};
            bool selected = false;
            if (!read(first + i, cells, selected)) return false;
            const int y = field.top + i * height;
            if (selected) list.Box(field.left, y, width, height, selection);
            if (!Print(surface, font, cells[0], {field.left + X[0], y, Width[0], height}, Width[0])
                || !Print(surface, font, cells[1], {field.left + X[1], y, Width[1], height}, Width[1])
                || !Print(surface, font, cells[2], {field.left + X[2], y, width, height}, width - X[2])) return false;
        }
        return true;
    }

private:
    static bool Print(Surface& surface, BitFont& font, PauseCell cell, const Rect& area, int limit);
};

inline RECT Pause_Field_Frame(RECT rect)
{
    InflateRect(&rect, 2, 2);
    return rect;
}

// The original sibling scroll bar paints last, including both bevel pixels.
// Keep the list layout width, cropping only its final composited viewport.
inline bool Clip_Pause_List(RECT& outer, RECT scrollbar)
{
    RECT overlap{};
    if (!IntersectRect(&overlap, &outer, &scrollbar)) return true;
    if (overlap.top != outer.top || overlap.bottom != outer.bottom || overlap.right != outer.right
        || overlap.left <= outer.left) return false;
    outer.right = overlap.left;
    return true;
}

// CopyDimmedBackground uses OD_Blend_Color(pixel, 0, alpha). Reuse the
// page's RGB565 shade, then match both bevels and their two averaged corners.
inline void Record_Pause_Frame(PageCommands& list, RECT field, unsigned alpha,
    unsigned light, unsigned shadow, unsigned middle)
{
    const auto w = field.right - field.left, h = field.bottom - field.top;
    list.Box(field.left, field.top, w, h, alpha, PageCommands::Shade);
    auto edge = [&](int i, unsigned first, unsigned last) {
        const int x = field.left - i, y = field.top - i;
        const int r = field.right + i - 1, b = field.bottom + i - 1;
        list.Box(x, y, r - x, 1, first);
        list.Box(x, y + 1, 1, b - y - 1, first);
        list.Box(r, y + 1, 1, b - y, last);
        list.Box(x + 1, b, r - x - 1, 1, last);
        list.Box(r, y, 1, 1, middle);
        list.Box(x, b, 1, 1, middle);
    };
    edge(2, light, shadow);
    edge(1, shadow, light);
}

// Draw_Menu_Edit_Run records the IME spans and the final two-pixel caret
// in a MenuPaint. Keep the same order when moving them into the pause panel.
inline bool Record_Pause_Input(PageCommands& list, const MenuPaint& paint, RECT outer)
{
    if (paint.failed) return false;
    // Once per edit paint, one operation per visible character or caret.
    // No scan of the save list or bitmap of the control.
    for (const auto& op : paint.quads) {
        const auto& r = op.rect;
        if (r.left < outer.left || r.top < outer.top || r.right > outer.right || r.bottom > outer.bottom) return false;
        if (op.mode == 1)
            list.Letter(r.left, r.top, r.right - r.left, r.bottom - r.top, paint.bytes.data() + op.offset,
                op.pitch, op.first, op.color);
        else if (!op.mode)
            list.Box(r.left, r.top, r.right - r.left, r.bottom - r.top, op.color);
        else return false;
    }
    return true;
}

inline void Add_Pause_Control(PauseControls& bounds, int id, RECT rect)
{
    InflateRect(&rect, 8, 8); // border, focus and text shadow
    UnionRect(&bounds, &bounds, &rect);
    // Keep the description separate on Save. Load and Delete have no
    // edit field, so the list itself forms their lower band.
    const bool upper = id == YR::Spawn::CoopBriefingLabel || id == IDC_MSGBOX_TEXT || id == 1036 || id == IDC_MISSION_SAVE_LIST || id == -1;
    auto& band = upper ? bounds.upper : bounds.lower;
    UnionRect(&band, &band, &rect);
}

inline bool Include_Pause_Control(HWND dialog, int id, PauseControls& bounds)
{
    RECT rect{};
    if (!Get_Display_Rect(GetDlgItem(dialog, id), &rect) || IsRectEmpty(&rect)) return false;
    Add_Pause_Control(bounds, id, rect);
    return true;
}

struct PauseBands { RECT upper, lower; };

inline PauseBands Pause_Bands(const PauseControls& controls)
{
    PauseBands bands{};
    // Keep a single backing patch for overlapping, reordered or clipped
    // controls. The same decision applies to the GPU mask and modal restore.
    if (!IntersectRect(&bands.upper, &controls, &controls.upper)
        || !IntersectRect(&bands.lower, &controls, &controls.lower)
        || bands.upper.bottom >= bands.lower.top) return {controls, {}};
    return bands;
}

inline bool Pause_Control_Area(HWND dialog, int type, PauseControls& controls)
{
    // Only controls in the playfield need a hole. Side buttons and the
    // help line occupy separate artwork outside the background rectangle.
    if (type == IDD_OPT_CTRL_SP || type == IDD_OPT_CTRL_MP) {
        // The scroll bar is inside the text bounds. Keep the software text
        // and bar visible through the DX11 background, including on refresh.
        if (YR::PauseFooter::Button(dialog) &&
            (!Include_Pause_Control(dialog, YR::PauseFooter::Version, controls) ||
             !Include_Pause_Control(dialog, YR::PauseFooter::About, controls))) return false;
        HWND label = GetDlgItem(dialog, YR::Spawn::CoopBriefingLabel);
        return !label || !(GetWindowLong(label, GWL_STYLE) & WS_VISIBLE) ||
            Include_Pause_Control(dialog, YR::Spawn::CoopBriefingLabel, controls);
    }
    if (type == IDD_MISSION_ABORT) return Include_Pause_Control(dialog, -1, controls);
    const int list = Pause_List_ID(type);
    if (!list || !Include_Pause_Control(dialog, 1036, controls) || !Include_Pause_Control(dialog, list, controls))
        return false;
    Include_Pause_Scrollbar(GetDlgItem(dialog, list), list, controls);
    return type != IDD_MISSION_SAVE || Include_Pause_Control(dialog, IDC_MISSION_SAVE_DESC, controls);
}

inline Rect Pause_Rect(RECT r) { return {r.left, r.top, r.right - r.left, r.bottom - r.top}; }

// A custom layout that overlaps a caption, prompt or button stays in software.
inline bool Reserve_Pause_Radar(PauseRegion& region, const Rect& at, const SHPStruct& image,
    int width, const RECT& title, const RECT& button, bool untitled = false)
{
    if (at.X != region.bounds.right || at.X + at.Width != width
        || at.Y < region.bounds.top || at.Y + at.Height > region.bounds.bottom
        || image.Flags == -1 || image.Get_Count() <= 0 || at.Width != image.Get_Width()
        || at.Height != image.Get_Height() || region.controls.right > at.X
        || (untitled ? !IsRectEmpty(&title) : IsRectEmpty(&title) || title.bottom + 8 > at.Y)
        || IsRectEmpty(&button) || button.top - 8 < at.Y + at.Height) return false;
    const auto frame = image.GetFrameBounds(0);
    if (frame.X < 0 || frame.Y < 0 || !frame.Is_Valid()
        || frame.X + frame.Width > at.Width || frame.Y + frame.Height > at.Height) return false;
    region.radar = {at.X, at.Y, width, at.Y + at.Height};
    region.bounds.right = width;
    return true;
}

// Only an aligned, uncompressed index plane can be sliced by row.
inline bool Pause_Strip_Frame(const RECT& radar, const Rect& at, const SHPStruct& image)
{
    if (IsRectEmpty(&radar) || at.X != radar.left || at.Y < 0 || !at.Is_Valid()
        || at.Width != radar.right - radar.left || image.Flags == -1 || image.Get_Count() <= 0
        || image.HasCompression(0) || image.Get_Width() != at.Width || image.Get_Height() != at.Height) return false;
    const auto frame = image.GetFrameBounds(0);
    return !frame.X && !frame.Y && frame.Width == at.Width && frame.Height == at.Height;
}

inline int Pause_Top_Rows(const RECT& radar, const RECT& title, const Rect& at, const SHPStruct& image,
    bool untitled = false)
{
    if (at.Y + at.Height != radar.top || !Pause_Strip_Frame(radar, at, image)) return 0;
    if (IsRectEmpty(&title)) return untitled ? at.Height : 0;
    const int first = (std::max)(at.Y, int(title.bottom) + 8);
    return (std::max)(0, int(radar.top) - first);
}

inline int Pause_Bottom_Rows(const PauseRegion& region, const RECT& button, const Rect& at,
    const SHPStruct& image)
{
    if (IsRectEmpty(&button) || at.Y != region.radar.bottom || !Pause_Strip_Frame(region.radar, at, image)) return 0;
    const int end = (std::min)(button.top - 8, region.bounds.bottom);
    return (std::clamp)(end - at.Y, 0, at.Height);
}

inline bool Record_Pause_Strip(PageCommands& list, ConvertClass& colors, const SHPStruct& image,
    const RECT& radar, int y, int rows, int skip)
{
    const int width = radar.right - radar.left;
    if (colors.Bytes_Per_Pixel() != 2 || rows <= 0 || skip < 0 || skip + rows > image.Get_Height()
        || width != image.Get_Width()) return false;
    const auto* pixels = image.GetPixels(0);
    if (!pixels) return false;
    colors.Set_Remap(nullptr);
    return list.Shape(radar.left, y, width, rows, radar.right, y + rows,
        pixels + skip * width, false, colors.Get_Translate_Table());
}

inline bool Record_Pause_Art(PageCommands& list, const PauseRegion& region, ConvertClass& colors,
    SHPStruct* shape, bool popup)
{
    auto rect = Pause_Rect(region.bounds);
    if (!IsRectEmpty(&region.radar)) rect.Width = region.radar.left - rect.X;
    if (!popup) Page_Box(list, rect, 0);
    if (!Page_Shape(list, colors, shape, {rect.X, rect.Y}, rect)) return false;
    // A hole exposes the list, edit or prompt, including the original backing
    // surface needed by focus changes. RGB565 black must stay opaque.
    const auto bands = Pause_Bands(region.controls);
    Page_Box(list, Pause_Rect(bands.upper), 65536);
    Page_Box(list, Pause_Rect(bands.lower), 65536);
    return true;
}

// Draw_Shape uses window-relative coordinates even for a partial clip.
// 'origin' and 'clip' are in screen space, 'target' can be a popup-local cache.
inline void Pause_Patch(Surface& dest, ConvertClass& colors, SHPStruct* shape, POINT origin,
    POINT target, RECT clip)
{
    if (IsRectEmpty(&clip)) return;
    const Point2D at(origin.x - clip.left, origin.y - clip.top);
    OffsetRect(&clip, -target.x, -target.y);
    Draw_Shape(dest, colors, reinterpret_cast<const ShapeSet*>(shape), 0, at, Pause_Rect(clip), SHAPE_WIN_REL);
}

inline void Pause_Patch(Surface& dest, ConvertClass& colors, SHPStruct* shape, POINT origin,
    POINT target, const PauseControls& controls)
{
    const auto bands = Pause_Bands(controls);
    Pause_Patch(dest, colors, shape, origin, target, bands.upper);
    Pause_Patch(dest, colors, shape, origin, target, bands.lower);
}

inline void Pause_Title_Base(Surface& dest, ConvertClass& colors, SHPStruct* image,
    const Rect& at, int retainedRows)
{
    Pause_Patch(dest, colors, image, {at.X, at.Y}, {},
        {at.X, at.Y, at.X + at.Width, at.Y + at.Height - retainedRows});
}

inline void Pause_Button_Base(Surface& dest, ConvertClass& colors, SHPStruct* image,
    const Rect& at, int retainedRows)
{
    Pause_Patch(dest, colors, image, {at.X, at.Y}, {},
        {at.X, at.Y + retainedRows, at.X + at.Width, at.Y + at.Height});
}

inline void Pause_Modal_Strip(Surface& dest, ConvertClass& colors, SHPStruct* image,
    const RECT& radar, int y, int rows, int skip, RECT popup)
{
    const RECT strip{radar.left, y, radar.right, y + rows};
    RECT part{};
    if (IntersectRect(&part, &strip, &popup))
        Pause_Patch(dest, colors, image, {radar.left, y - skip}, {popup.left, popup.top}, part);
}

inline constexpr int PauseTileHeight = 50;
inline constexpr int MaxPauseTiles = 2048 / PauseTileHeight;

// Each complete tile has the same indexed source. One dispatch uses a
// separate destination per z slice, exactly as the page glyph batches do.
inline bool Record_Pause_Tiles(PageCommands& list, const PauseRegion& region, ConvertClass& colors,
    const SHPStruct& tile)
{
    const int height = tile.Get_Height();
    if (height != PauseTileHeight || region.tileCount <= 0 || region.tileCount > MaxPauseTiles
        || IsRectEmpty(&region.radar) || region.tileTop < region.radar.bottom
        || region.tileTop + region.tileCount * height > region.bounds.bottom) return false;
    const auto start = list.ops.size();
    list.ops.reserve(start + region.tileCount);
    if (!Record_Pause_Strip(list, colors, tile, region.radar, region.tileTop, height, 0)
        || list.ops.size() == start) return false;
    auto op = list.ops.back();
    // A page command contains one destination. On dialog paint append at
    // most 39 more 48-byte placements, without duplicating pixels or palette.
    for (int i = 1; i < region.tileCount; ++i) {
        op.y += height;
        list.ops.push_back(op);
    }
    list.runs.back().count = region.tileCount;
    return true;
}

// The software cache needs only the two occupied ends. A modal instead
// restores the covered middle, starting directly at the first touched tile.
inline void Pause_Tile_Patch(Surface& dest, ConvertClass& colors, SHPStruct* tile,
    const RECT& radar, int top, int end, RECT area)
{
    const int h = tile->Get_Height();
    if (h != PauseTileHeight || top >= end || area.bottom <= top || area.top >= end) return;
    const int first = top + (std::max)(0, int(area.top) - top) / h * h;
    end = (std::min)(end, int(area.bottom));
    // Each SHP draw has one source origin. Visit only intersecting copies
    // on a paint or modal capture, never during normal frame presentation.
    for (int y = first; y < end; y += h)
        Pause_Modal_Strip(dest, colors, tile, radar, y, h, 0, area);
}

// Borrow these resources only while painting. Device recreation uses the
// indexed rows copied into PageCommands, never this view of the MIX data.
struct PauseRadarArt {
    ConvertClass* side;
    SHPStruct *credits, *top;
    ConvertClass* radarColors;
    SHPStruct *radar, *bottom, *tile;

    void Trim(PauseRegion& region, const RECT& title, const RECT& button, bool untitled,
        const Rect& heading, const Rect& above, const Rect& below) const
    {
        region.credits = false;
        region.radarTopRows = region.radarBottomRows = 0;
        if (!side) return;
        if (top) {
            region.radarTopRows = Pause_Top_Rows(region.radar, title, above, *top, untitled);
            region.credits = untitled && region.radarTopRows > 0 && region.radarTopRows == above.Height && credits
                && heading.Y == 0 && heading.Height == above.Y && Pause_Strip_Frame(region.radar, heading, *credits);
        }
        if (bottom) region.radarBottomRows = Pause_Bottom_Rows(region, button, below, *bottom);
    }

    void Tiles(PauseRegion& region, const RECT& buttons, const RECT& back, const Rect& at, int count) const
    {
        region.tileTop = region.tileCount = 0;
        // Layout uses SIDE2.SHP for spacing but draws SIDE2B.SHP. Only the
        // regular 50-row pitch is eligible (at most 40 tiles in a 2048 panel).
        if (!side || !tile || !bottom || at.Height != PauseTileHeight || count <= 0 || count > MaxPauseTiles
            || at.Y != region.radar.bottom + bottom->Get_Height() || !Pause_Strip_Frame(region.radar, at, *tile)
            || IsRectEmpty(&buttons) || IsRectEmpty(&back)) return;
        const int start = (std::max)(at.Y, int(buttons.bottom) + 8);
        const int end = (std::min)(back.top - 8, region.bounds.bottom);
        if (end <= start) return;
        const int first = (start - at.Y + at.Height - 1) / at.Height;
        const int last = (std::min)(count, (end - at.Y) / at.Height);
        if (last <= first) return;
        region.tileTop = at.Y + first * at.Height;
        region.tileCount = last - first;
    }

    bool Record(PageCommands& list, const PauseRegion& region) const
    {
        const auto& r = region.radar;
        const int upper = region.radarTopRows, lower = region.radarBottomRows;
        const Rect rect = Pause_Rect(r);
        if (!radar || !radarColors || !rect.Is_Valid()) return false;
        if (region.credits && (!side || !credits
            || !Record_Pause_Strip(list, *side, *credits, r, 0, credits->Get_Height(), 0))) return false;
        if (upper && (!side || !top || !Record_Pause_Strip(list, *side, *top, r, r.top - upper, upper,
            top->Get_Height() - upper))) return false;
        if (!Page_Shape(list, *radarColors, radar, rect.Top_Left(), rect)) return false;
        if (lower && (!side || !bottom || !Record_Pause_Strip(list, *side, *bottom, r, r.bottom, lower, 0))) return false;
        return !region.tileCount || (side && tile && Record_Pause_Tiles(list, region, *side, *tile));
    }

    void Restore(Surface& dest, const PauseRegion& region, RECT popup) const
    {
        const auto& r = region.radar;
        if (IsRectEmpty(&r) || popup.right <= r.left || popup.left >= r.right) return;
        const int upper = region.radarTopRows, lower = region.radarBottomRows;
        if (region.credits && side && credits)
            Pause_Modal_Strip(dest, *side, credits, r, 0, credits->Get_Height(), 0, popup);
        if (upper && side && top)
            Pause_Modal_Strip(dest, *side, top, r, r.top - upper, upper, top->Get_Height() - upper, popup);
        if (radar && radarColors)
            Pause_Modal_Strip(dest, *radarColors, radar, r, r.top, r.bottom - r.top, 0, popup);
        if (lower && side && bottom)
            Pause_Modal_Strip(dest, *side, bottom, r, r.bottom, lower, 0, popup);
        if (region.tileCount && side && tile)
            Pause_Tile_Patch(dest, *side, tile, r, region.tileTop,
                region.tileTop + region.tileCount * tile->Get_Height(), popup);
    }
};

inline void Pause_Modal_Band(Surface& dest, ConvertClass& colors, SHPStruct* shape,
    POINT target, RECT part, const RECT& controls)
{
    RECT hole{};
    if (!IntersectRect(&hole, &part, &controls)) {
        Pause_Patch(dest, colors, shape, {}, target, part);
        return;
    }
    Pause_Patch(dest, colors, shape, {}, target, {part.left, part.top, part.right, hole.top});
    Pause_Patch(dest, colors, shape, {}, target, {part.left, hole.top, hole.left, hole.bottom});
    Pause_Patch(dest, colors, shape, {}, target, {hole.right, hole.top, part.right, hole.bottom});
    Pause_Patch(dest, colors, shape, {}, target, {part.left, hole.bottom, part.right, part.bottom});
}

// The validated description has a separate lower band. A list either
// occupies the upper group (Save), its own lower group (Load/Delete) or
// a merged band with no retained edit. Leave scrollbar and caption pixels
// intact, even when only one of the two fields succeeded.
inline void Pause_Control_Patches(Surface& dest, ConvertClass& colors, SHPStruct* shape,
    const PauseControls& controls, const PauseFields& fields)
{
    auto patch = [&](RECT band) {
        if (IsRectEmpty(&band)) return;
        RECT part{};
        const auto& omit = IntersectRect(&part, &band, &fields.list) ? fields.list : fields.edit;
        Pause_Modal_Band(dest, colors, shape, {}, band, omit);
    };
    const auto bands = Pause_Bands(controls);
    patch(bands.upper);
    patch(bands.lower);
}

// Restore only the missing background beneath a modal. Each half contains
// at most one control band, including when the popup starts in the gap.
inline void Pause_Modal_Base(Surface& dest, ConvertClass& colors, SHPStruct* shape,
    const PauseRegion& region, RECT popup)
{
    RECT part{};
    if (!IntersectRect(&part, &region.bounds, &popup)) return;
    // The separate side shapes restore their own footprint.
    if (!IsRectEmpty(&region.radar)) {
        part.right = (std::min)(part.right, region.radar.left);
        if (part.left >= part.right) return;
    }
    const POINT target{popup.left, popup.top};
    const auto bands = Pause_Bands(region.controls);
    if (!IsRectEmpty(&bands.lower) && part.bottom > bands.lower.top) {
        RECT lower = part;
        lower.top = (std::max)(part.top, bands.lower.top);
        Pause_Modal_Band(dest, colors, shape, target, lower, bands.lower);
        part.bottom = lower.top;
    }
    if (part.top < part.bottom) Pause_Modal_Band(dest, colors, shape, target, part, bands.upper);
}

void Restore_Pause_Modal_Base(Surface& surface, RECT area);

} // namespace YR::Display
