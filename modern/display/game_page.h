// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "game_menu.h"
#include "ui_colors.h"
#include "game/vector_font.h"

#include <algorithm>
#include <span>
#include <vector>

namespace YR::Display {

// Source pixels and clipped drawing instructions survive MIX unload, closing
// a preview and device replacement. There are no borrowed assets on replay.
struct PageCommands {
    enum Kind : unsigned { Fill, Outline, Shade, Image, Indexed, Glyph, CreditsFade, GrayGlyph };
    struct Op {
        int x, y, w, h;
        unsigned kind, ink, offset, pitch;
        unsigned sourceWidth, sourceHeight, palette, skip;
    };
    static_assert(sizeof(Op) == 48);
    struct Run { unsigned first, count, width, height; };

    std::vector<Op> ops;
    std::vector<unsigned> storage;
    // Keep optional colors out of the legacy data upload. A large PCX must
    // never push the original page past the D3D input buffer limit.
    std::vector<BGRA8> storage888;
    std::vector<Run> runs;
    POINT origin{};

    void Clear()
    {
        origin = {};
        ops.clear();
        storage.clear();
        storage888.clear();
        runs.clear();
    }

    void Box(int x, int y, int w, int h, unsigned ink, Kind kind = Fill)
    {
        if (w > 0 && h > 0) Push({x, y, w, h, kind, ink});
    }

    void Letter(int x, int y, int w, int h, const void* bits, unsigned pitch, unsigned skip, unsigned color, bool gray = false)
    {
        if (w > 0 && h > 0) Push({x, y, w, h, gray ? GrayGlyph : Glyph, color, Store(bits, pitch * h), pitch, 0, 0, 0, skip});
    }

    void Bitmap(int x, int y, int w, int h, const void* pixels, unsigned pitch, unsigned sw,
        unsigned sh, unsigned key = 65536, std::span<const BGRA8> colors = {})
    {
        // A clipped image can start in the middle of a row. Its last
        // visible pixel may also be the last pixel in the source buffer.
        if (w > 0 && h > 0 && sw && sh && sw <= pitch / 2) {
            const auto offset = Store(pixels,pitch*(sh-1)+sw*2);
            const auto high = colors.size() == std::size_t(sw)*sh ? StoreColors(colors) : 0;
            Push({x,y,w,h,Image,key,offset,pitch,sw,sh,0,high});
        }
    }

    bool Shape(int x, int y, int w, int h, int right, int bottom, const unsigned char* indices,
        bool rle, const void* colors, int left = 0, int top = 0, std::span<const BGRA8> high = {})
    {
        const int width = (std::min)(w, right - x);
        const int height = (std::min)(h, bottom - y);
        const int dx = (std::max)(0, left - x), dy = (std::max)(0, top - y);
        if (width <= dx || height <= dy) return true;
        if (!indices || !colors || w > 8192 || h > 8192) return false;
        const unsigned offset = Store(rle ? nullptr : indices, w * h);
        if (rle && !Decode_Menu_Shp_Rows(indices, w, h,
            reinterpret_cast<unsigned char*>(storage.data()) + offset, true)) return false;
        const auto palette = Store(colors,512);
        const auto precise = high.size() == 256 ? StoreColors(high) : 0u;
        Push({x+dx,y+dy,width-dx,height-dy,Indexed,0,offset+dy*w+dx,unsigned(w),0,0,palette,precise});
        return true;
    }

    // Copy only a control's source indices from the already decoded pause art.
    // The original background is black followed by the indexed playfield.
    bool Pause_Patch_From(const PageCommands& art, RECT field)
    {
        if (this == &art || art.ops.size() < 2 || art.ops[0].kind != Fill || art.ops[1].kind != Indexed
            || IsRectEmpty(&field)) return false;
        const auto& op = art.ops[1];
        const int x = field.left - art.origin.x - op.x, y = field.top - art.origin.y - op.y;
        const int w = field.right - field.left, h = field.bottom - field.top;
        if (x < 0 || y < 0 || x + w > op.w || y + h > op.h) return false;
        const auto* bytes = reinterpret_cast<const unsigned char*>(art.storage.data());
        const unsigned offset = Store(nullptr, w * h);
        auto* indices = reinterpret_cast<unsigned char*>(storage.data()) + offset;
        // Only on parent paint. Cropped SHP rows have a larger source pitch.
        for (int row = 0; row < h; ++row)
            std::memcpy(indices + row * w, bytes + op.offset + (y + row) * op.pitch + x, w);
        Box(field.left, field.top, w, h, 0);
        const auto palette = Store(bytes+op.palette,512);
        const auto precise = op.skip && op.skip - 1u <= art.storage888.size() &&
            art.storage888.size() - (op.skip - 1u) >= 256
            ? StoreColors({art.storage888.data() + (op.skip - 1u), 256}) : 0u;
        Push({field.left,field.top,w,h,Indexed,0,offset,unsigned(w),0,0,palette,precise});
        return true;
    }

    // A modal or fallback can reconstruct a clipped local surface. A field
    // falling back needs just the black fill and SHP before the control masks.
    void Replay(void* pixels, unsigned pitch, int width, int height, POINT target = {},
        size_t limit = std::dynamic_extent) const
    {
        const auto* base = reinterpret_cast<const unsigned char*>(storage.data());
        for (auto op : std::span(ops).first((std::min)(limit, ops.size()))) {
            op.x += origin.x - target.x;
            op.y += origin.y - target.y;
            if (op.y >= height || op.y + op.h <= 0 || op.x >= width || op.x + op.w <= 0) continue;
            const int right = (std::min)(op.w, width - op.x);
            const int left = (std::max)(0, -op.x);
            const int bottom = (std::min)(op.h, height - op.y);
            for (int y = (std::max)(0, -op.y); y < bottom; ++y) {
                auto* row = reinterpret_cast<unsigned short*>(static_cast<unsigned char*>(pixels) + (op.y + y) * pitch);
                auto* dst = row + (op.x + left);
                if (op.kind == GrayGlyph) {
                    YR::Text::BlendGlyphRow(dst, base + op.offset + y * op.pitch + op.skip + left,
                        right - left, op.ink);
                    continue;
                }
                if (op.kind == Image && op.sourceWidth == static_cast<unsigned>(op.w)) {
                    const auto* src = base + op.offset + (y * op.sourceHeight / op.h) * op.pitch + 2 * left;
                    if (op.ink > 65535) {
                        std::memcpy(dst, src, (right - left) * sizeof(*dst));
                        continue;
                    }
                    if (YR::Simd::TryKeyCopy<2>(dst, src, right - left, static_cast<unsigned short>(op.ink))) continue;
                }
                for (int x = left; x < right; ++x) {
                    auto& out = row[op.x + x];
                    switch (op.kind) {
                    case Fill: out = static_cast<unsigned short>(op.ink); break;
                    case Outline:
                        if (!x || !y || x == op.w - 1 || y == op.h - 1) out = static_cast<unsigned short>(op.ink);
                        break;
                    case CreditsFade:
                    case Shade: {
                        const unsigned edge = (std::min)(y + op.y, height - 1 - y - op.y);
                        const unsigned keep = op.kind == Shade ? 255 - op.ink : (edge ? edge * 8 - 1 : 0);
                        out = static_cast<unsigned short>(((out >> 11) * keep >> 8 << 11)
                            | (((out >> 5) & 63) * keep >> 8 << 5) | ((out & 31) * keep >> 8));
                        break;
                    }
                    case Image: {
                        const auto* src = base + op.offset + (y * op.sourceHeight / op.h) * op.pitch;
                        const unsigned short value = reinterpret_cast<const unsigned short*>(src)[x * op.sourceWidth / op.w];
                        if (value != op.ink) out = value;
                        break;
                    }
                    case Indexed: {
                        const unsigned index = base[op.offset + y * op.pitch + x];
                        if (index) out = reinterpret_cast<const unsigned short*>(base + op.palette)[index];
                        break;
                    }
                    case Glyph: {
                        const unsigned bit = x + op.skip;
                        if (base[op.offset + y * op.pitch + bit / 8] & (128 >> (bit % 8)))
                            out = static_cast<unsigned short>(op.ink);
                        break;
                    }
                    }
                }
            }
        }
    }

private:
    // Image/Indexed never used skip in the legacy decoder. Element index+1
    // addresses only the optional stream and keeps the old Op layout.
    unsigned StoreColors(std::span<const BGRA8> colors) noexcept
    {
        constexpr std::size_t limit = 32u * 1024 * 1024 / sizeof(BGRA8);
        const auto first = storage888.size();
        if (colors.empty() || first > limit || colors.size() > limit - first) return 0;
        try {
            storage888.insert(storage888.end(), colors.begin(), colors.end());
            return unsigned(first) + 1u;
        } catch (const std::bad_alloc&) {
            return 0; // The original 565 rows have already been recorded.
        }
    }

    unsigned Store(const void* data, unsigned size)
    {
        const auto start = storage.size();
        storage.resize(start + (size + 3) / 4);
        if (data) std::memcpy(storage.data() + start, data, size);
        return unsigned(start * 4);
    }

    void Push(Op op)
    {
        op.x -= origin.x;
        op.y -= origin.y;
        // Adjacent nonoverlapping letters share one dispatch. A new line,
        // overstrike or non-text command starts a new ordered run.
        if ((op.kind == Glyph || op.kind == GrayGlyph) && !ops.empty() && ops.back().kind == op.kind && ops.back().y == op.y
            && ops.back().x + ops.back().w <= op.x && runs.back().count < 65535) {
            auto& run = runs.back();
            ++run.count;
            run.width = (std::max)(run.width, unsigned(op.w));
            run.height = (std::max)(run.height, unsigned(op.h));
        } else {
            runs.push_back({unsigned(ops.size()), 1, unsigned(op.w), unsigned(op.h)});
        }
        ops.push_back(op);
    }
};

// Only active within the scoped calls which use the game's BitText layout.
struct PageCapture {
    const void* surface;
    PageCommands* list;
    inline static thread_local PageCapture* current = nullptr;
    PageCapture* previous;

    PageCapture(const void* target, PageCommands* commands)
        : surface(target), list(commands), previous(current) { current = commands ? this : nullptr; }
    ~PageCapture() { current = previous; }
    static PageCommands* For(const void* target)
    {
        return current && current->surface == target ? current->list : nullptr;
    }
};

enum class PanelSlot : unsigned {
    Preview, Campaign0, Campaign1, Campaign2, Campaign3,
    ScoreAnimation, ScoreDecoration, ScoreBar, ScoreText = ScoreBar + 10, Count = ScoreText + 47,
    MapProgress = Campaign3, // Map generation and campaign selection have different owners.
    // Separate pause and confirmation sets. Slot zero is always the original art.
    PauseArt = 0, PauseCaption, PauseTitle, PauseHelp, PauseEditFrame, PauseEdit, PauseListFrame, PauseRows, PauseCount
};

// The co-op dialog uses host, ready and two flags in place of result bars.
// Both dialogs can reuse these slots because changing owner retires the set.
inline constexpr PanelSlot Score_Pcx_Slot(int dialog, int id)
{
    constexpr unsigned first = unsigned(PanelSlot::ScoreBar);
    if (dialog == 0xbc6) {
        if (id == 0x6d2 || id == 0x6d3) return PanelSlot(first + id - 0x6d2);
        if (id == 0x6da || id == 0x6db) return PanelSlot(first + 2 + id - 0x6da);
        return PanelSlot::Count;
    }
    if (dialog != 0x108 || id < 0x78f || id > 0x798) return PanelSlot::Count;
    // Two headers precede the eight player bars in paint order.
    const int index = id == 0x78f ? 2 : id < 0x792 ? id - 0x790 : id - 0x78f;
    return PanelSlot(first + index);
}

// The multiplayer result has eight rows of five cells, five column
// headings, a game number and an elapsed time. Dialogs are mutually exclusive.
inline constexpr PanelSlot Score_Text_Slot(int dialog, int id)
{
    constexpr unsigned first = unsigned(PanelSlot::ScoreText);
    if (dialog == 0x108 || dialog == 0xbc6) {
        if (dialog == 0xbc6) {
            // The co-op intermission has two players and a status column.
            // IDs 0x411 and 0x412 are player combo boxes on this dialog.
            if (id >= 0x781 && id <= 0x78a) return PanelSlot(first + id - 0x781);
            if (id == 0x5c8) return PanelSlot(first + 10);
            if (id == 0x70a || id == 0x70b) return PanelSlot(first + 11 + id - 0x70a);
        } else {
            if (id >= 0x411 && id <= 0x420) return PanelSlot(first + id - 0x411);
            if (id >= 0x6a3 && id <= 0x6ba) return PanelSlot(first + 16 + id - 0x6a3);
            if (id == 0x6d2) return PanelSlot(first + 45);
        }
        if (id >= 0x69d && id <= 0x6a0) return PanelSlot(first + 40 + id - 0x69d);
        if (id == 0x78b) return PanelSlot(first + 44);
        if (id == 0x3ea) return PanelSlot(first + 46);
    } else if (dialog == 0x103) {
        if (id >= 0x6ef && id <= 0x6f6) return PanelSlot(first + id - 0x6ef);
        if (id == 0x69f) return PanelSlot(first + 8);
    } else if (dialog == 0xbc7) {
        if (id >= 0x732 && id <= 0x740) return PanelSlot(first + id - 0x732);
        if (id >= 0x781 && id <= 0x78a) return PanelSlot(first + 15 + id - 0x781);
        if (id == 0x3ea) return PanelSlot(first + 25);
    }
    return PanelSlot::Count;
}

// Held for a synchronous paint only. Source identity is used to retire a
// preview when a new selection replaces it before the next window paint.
PageCommands* Begin_Game_Panel(HWND dialog, HWND control, PanelSlot slot, RECT area, const void* source = nullptr);
bool Show_Game_Panel();
bool Has_Parent_Preview(HWND dialog, HWND control, const void* source) noexcept;
void Remove_Game_Preview(const void* source) noexcept;

// Win32 clips the combined bounds in place. Keep the two control groups
// as well so the panel can own the background between them.
struct PauseControls : RECT {
    RECT upper{}, lower{};
    PauseControls() : RECT{} {}
};

struct PauseFields {
    RECT list{}, edit{};
};

// A modal can be painted before the dialog stack switches its top HWND.
// Keep the two images independent until WM_NCDESTROY or replacement.
struct PauseRegion {
    RECT bounds{};
    PauseControls controls{};
    PauseFields omitted{}; // parent software backing supplied lazily on fallback
    // WWMessageBox replaces VisibleSurface with shell art before opening.
    // Save/load wait dialogs instead preserve the current visible frame.
    bool shellBackdrop{};
    // Only exposed artwork between the title and first button extends
    // the panel to the right. The abort dialog has no title.
    RECT radar{};
    int radarTopRows{}; // Bottom rows of TOP.SHP immediately above the radar.
    int radarBottomRows{}; // First rows of SIDE1.SHP below the radar.
    bool credits{}; // Entire CREDITS.SHP above TOP.SHP.
    int tileTop{}, tileCount{}; // Uncovered SIDE2B.SHP tiles between button groups.
};
void Pause_Shell_Backdrop() noexcept;
PageCommands* Begin_Pause_Art(HWND window, const PauseRegion& region, bool popup);
bool Show_Pause_Art(bool popup);
PageCommands* Begin_Pause_Control(HWND dialog, HWND control, PanelSlot slot, RECT rect, bool popup);
void Restore_Pause_Controls(void* pixels, unsigned pitch, RECT area);
PageCommands* Begin_Pause_Field(HWND dialog, HWND control, PanelSlot slot, RECT outer, RECT field);
bool Pause_Field_Ready(HWND dialog, HWND control, PanelSlot slot, RECT outer);
PauseFields Omit_Pause_Fields(HWND dialog);
bool Missing_Pause_Field(HWND dialog, PanelSlot slot);
void Restore_Pause_Field(HWND dialog, PanelSlot slot, void* pixels, unsigned pitch, SIZE size);
bool Pause_Underlay(PauseRegion& region);
void Clear_Pause_Art(HWND window, bool popup);

enum class PageType { Loading, Startup, Credits };
struct GamePage {
    PageType type{};
    SIZE size{};
    PageCommands background, overlay;
    bool visible{};
    bool scroll{};
    void (*restore)(){};

    void Begin_Credits(bool fresh)
    {
        background.Clear();
        scroll = !fresh;
        if (fresh) background.Box(0, 0, size.cx, size.cy, 0);
        else {
            background.Box(0, 0, size.cx, 34, 0);
            background.Box(0, size.cy - 34, size.cx, 34, 0);
        }
    }

    void Fade_Credits()
    {
        background.Box(0, 0, size.cx, 32, 0, PageCommands::CreditsFade);
        background.Box(0, size.cy - 32, size.cx, 32, 0, PageCommands::CreditsFade);
    }
};

inline GamePage gamePage;
bool Begin_Game_Page(PageType type, int width, int height);
bool Show_Game_Page();
void Close_Game_Page() noexcept;

} // namespace YR::Display
