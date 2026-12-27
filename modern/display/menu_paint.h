// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "ui_colors.h"
#include <windows.h>
#include <cstdint>
#include <cstring>
#include <vector>

namespace YR::Display {

enum class MenuPlane : unsigned { Control, Drop, Tooltip, Backdrop, Transition };

// Settings controls are already uploaded when the right strip opens, but
// must stay hidden until the parent copies the rest of the page.
struct MenuStripOnly {
    static inline thread_local HWND current{};
    HWND previous = current;
    explicit MenuStripOnly(HWND dialog) { current = dialog; }
    ~MenuStripOnly() { current = previous; }
};

struct MenuHandoff;

// One ordered list per WM_PAINT. Rectangles are half-open in logical pixels.
// Keep FNT rows packed, including any padding. No font or surface pointers
// survive the synchronous upload, including when a dialog replaces its font.
struct MenuPaint {
    struct Quad {
        RECT rect;
        unsigned mode, offset, pitch, first;
        unsigned color, width, height, key;
    };
    static_assert(sizeof(Quad) == 48);
    static constexpr unsigned MaxQuads = 4096, MaxBytes = 2 * 1024 * 1024;
    std::vector<Quad> quads;
    std::vector<std::uint8_t> bytes;
    // Quads with mode 8 may record one 1-based offset into this optional
    // stream. The mask, handoff and software renderer still use bytes.
    static constexpr std::size_t MaxColors = 256 * 256;
    std::vector<BGRA8> colors888;
    bool failed = false;
    RECT dim{};
    int alpha = -1;
    // Submit the complete slide once. Subsequent steps carry only the
    // length of the ordered prefix, including any hidden lead-in frames.
    unsigned transitionCount{};
    MenuHandoff* finish{}; // Synchronous transfer of a completed slide only.

    void Reset() noexcept
    {
        quads.clear();
        bytes.clear();
        colors888.clear();
        failed = false;
        dim = {};
        alpha = -1;
        transitionCount = 0;
        finish = nullptr;
    }

    void Fill(RECT rect, unsigned color)
    {
        if (!IsRectEmpty(&rect)) Append({rect, 0, 0, 0, 0, color & 65535u});
    }

    void Glyph(RECT rect, const void* data, int pitch, int first, unsigned color, bool gray = false)
    {
        if (IsRectEmpty(&rect)) return;
        const unsigned height = rect.bottom - rect.top;
        if (!data || pitch < 1 || pitch > 256 || first < 0 || rect.right - rect.left > pitch * (gray ? 1 : 8) - first
            || height > 256) {
            failed = true;
            return;
        }
        const auto offset = Copy(data, pitch * height);
        Append({rect, gray ? 10u : 1u, offset, unsigned(pitch), unsigned(first), color & 65535u});
    }

    // Source PCX rows, never an image of a rendered control. Tiling uses
    // the original centered margins, including the partial final tile.
    void Image(RECT rect, SIZE size, const void* data, unsigned pitch, bool tile = false,
        unsigned key = 0x10000, int tint = -1, unsigned tintColor = 0)
    {
        if (IsRectEmpty(&rect)) return;
        if (!data || size.cx <= 0 || size.cy <= 0 || size.cx > 4096 || size.cy > 4096
            || pitch < unsigned(size.cx * 2) || pitch > 65536 || tint < -1 || tint > 255) {
            failed = true;
            return;
        }
        const unsigned row = size.cx * 2;
        const unsigned offset = unsigned(bytes.size());
        if (row * size.cy > MaxBytes - offset || failed) {
            failed = true;
            return;
        }
        if (pitch == row) Copy(data, row * size.cy);
        else {
            bytes.resize(offset + row * size.cy);
            // A subrectangle of a pitched source has disjoint rows. Only
            // copy its own source bytes once per paint, not the parent image.
            for (int y = 0; y < size.cy; ++y)
                std::memcpy(bytes.data() + offset + y * row, static_cast<const std::uint8_t*>(data) + y * pitch, row);
        }
        Append({rect, tile ? 3u : 2u, offset, row, unsigned(tint + 1), tintColor & 65535u,
            unsigned(size.cx), unsigned(size.cy), key});
    }

    void Border(RECT outer, unsigned light, unsigned shadow, unsigned middle,
        unsigned gapLeft = 0, unsigned gapRight = 0)
    {
        if (outer.right - outer.left < 4 || outer.bottom - outer.top < 4) {
            failed = true;
            return;
        }
        Append({outer, 4, 0, gapLeft, gapRight, light & 65535u, shadow & 65535u, middle & 65535u, 0});
    }

    // ListBoxHandler emits its background first. Reference those same
    // bytes for the translucent ends of a ping bar, or the selected fill.
    void Ping(POINT start, int amount, unsigned color, int selection)
    {
        const int count = (32 * amount) >> 16;
        if (count < 0) return;
        const RECT bar{start.x, start.y, start.x + (count ? count : 1), start.y + 12};
        if (failed || quads.empty() || quads.front().mode != 2) {
            failed = true;
            return;
        }
        const auto& base = quads.front();
        if (bar.left < base.rect.left || bar.top < base.rect.top || bar.right > base.rect.right
            || bar.bottom > base.rect.bottom || base.width != unsigned(base.rect.right - base.rect.left)
            || base.height != unsigned(base.rect.bottom - base.rect.top)) {
            failed = true;
            return;
        }
        const unsigned offset = base.offset + (bar.top - base.rect.top) * base.pitch + (bar.left - base.rect.left) * 2;
        Append({bar, 9, offset, base.pitch, base.first, color & 65535u, 0, 0, unsigned(selection)});
    }

    unsigned CapturePalette(const void* table)
    {
        const auto source = UiPalette888(table);
        if (source.empty()) return 0;
        // Consecutive frames normally share one converter. Compare one
        // palette on capture to also detect a low-bit-only remap in place.
        const auto count = colors888.size();
        if (count >= 256 && !std::memcmp(colors888.data() + (count - 256), source.data(), source.size_bytes()))
            return unsigned(count - 256) + 1;
        if (count > MaxColors - 256) return 0;
        try {
            colors888.insert(colors888.end(), source.begin(), source.end());
            return unsigned(count) + 1;
        } catch (const std::bad_alloc&) {
            return 0;
        }
    }

    unsigned Copy(const void* data, unsigned size)
    {
        const auto offset = unsigned(bytes.size());
        if (failed || size > MaxBytes - offset) {
            failed = true;
            return 0;
        }
        bytes.resize(offset + size);
        std::memcpy(bytes.data() + offset, data, size);
        return offset;
    }

    void Append(Quad quad)
    {
        if (quads.size() == MaxQuads) failed = true;
        if (!failed) quads.push_back(quad);
    }
};

// The device batch owns the decoded source as well as the GPU buffer.
// No MIX, HWND property or surface is dereferenced after a layer change.
// The window thread can look up the sole live handoff without a map walk.
struct MenuHandoff {
    static inline thread_local MenuHandoff* current{};
    HWND dialog{}, item{};
    const void* surface{};
    SIZE size{};
    MenuPaint source;
    unsigned first{};
    RECT bounds{}, changed{}, upload{}, lastRead{};
    bool published{}, masked{};
    unsigned pitch{};
    std::vector<std::uint32_t> released;

    // A cache read and the corresponding visible blit need not be
    // adjacent. Each word describes 16 logical pixels: low bits belong
    // to AlternateSurface, high bits to the already published RGB565 base.
    bool Publish(const void* target, RECT area) noexcept
    {
        if (target != surface) return false;
        if (area.left <= bounds.left && area.top <= bounds.top
            && area.right >= bounds.right && area.bottom >= bounds.bottom) published = true;
        RECT part;
        if (!IntersectRect(&part, &area, &changed)) return true;
        const unsigned left = part.left - bounds.left, right = part.right - bounds.left;
        // Transfer only touched words on a software publish. Edge masks
        // keep adjacent, not-yet-copied controls on the GPU.
        for (LONG y = part.top; y < part.bottom; ++y) {
            auto* row = released.data() + (y - bounds.top) * pitch;
            for (unsigned i = left >> 4; i <= (right - 1) >> 4; ++i) {
                unsigned bits = row[i];
                if (i == left >> 4) bits &= 0xffffu << (left & 15);
                if (i == (right - 1) >> 4) bits &= 0xffffu >> ((-right) & 15);
                row[i] |= bits << 16;
            }
        }
        UnionRect(&upload, &upload, &part);
        // Trim a published edge in constant time. A cut through the
        // middle keeps a conservative box, never a list of fragments.
        SubtractRect(&changed, &changed, &part);
        return true;
    }

    bool Matches(const void* target, int width, int height) const noexcept
    {
        return surface == target && size.cx == width && size.cy == height;
    }
};

// The window thread can reenter owner draw. A nested paint temporarily
// suspends the recorder, so it cannot append to its parent's draw list.
struct MenuCapture {
    static inline thread_local MenuCapture* current{};
    MenuPaint& paint;
    const void* surface;
    const void* font{};
    MenuCapture* previous;

    MenuCapture(MenuPaint& list, const void* target)
        : paint(list), surface(target), previous(current) { current = this; }
    ~MenuCapture() { current = previous; }
};

inline constexpr unsigned MenuPaintDrawn = 1u << 12;
inline constexpr unsigned MenuBackdropDrawn = 1u << 13;
bool Menu_Backdrop_Ready(HWND dialog) noexcept;
bool Menu_Backdrop_Available(HWND dialog) noexcept;
bool Menu_Movie_Ready(HWND dialog) noexcept;
void Hold_Menu_Movie_Frame(HWND dialog, bool hold) noexcept;
void Fail_Menu_Backdrop(HWND dialog) noexcept;
void Destroy_Game_Menu_Item(HWND window) noexcept;
bool Set_Menu_Paint(HWND dialog, HWND window, const MenuPaint& paint, MenuPlane plane);

} // namespace YR::Display
