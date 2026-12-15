// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <windows.h>

#include <cstdint>
#include <cstring>

namespace YR::Display {

enum class MenuItem : unsigned {
    Decoration, Detail, Difficulty, Scroll, Music, Sound, Voice, Speed, Connection, Count
};

inline constexpr unsigned MenuTextureLimit = 128;
inline constexpr unsigned MenuTrackDrawn = 1u << static_cast<unsigned>(MenuItem::Count);

// Full client area, excluding the two-pixel bevel. The thumb starts at
// least one pixel into the track. Zero denotes an ordinary artwork draw.
struct MenuTrack {
    SIZE size;
    int gripLeft;
    int backgroundAlpha;
    unsigned light, shadow, middle;
    int gripWidth;
    int number = -1; // The settings dialogs use 0..10, or no readout.
    unsigned textColor = 0;
    int lineHeight = 0;
    int spacing = 0;
};

struct MenuTrackImage {
    SIZE size;
    const void* pixels;
    unsigned pitch;
};

// Borrowed only during upload. A GAME.FNT symbol is a width byte followed
// by MSB-first rows. The symbol table uses one-based bitmap indices.
struct MenuNumberArt {
    MenuTrackImage left, center, right;
    const std::uint16_t* symbols;
    const std::uint8_t* bitmaps;
    int count, symbolBytes, stride, height;
};

// TrackBarHandler draws the number bevel after the grip, even for the empty
// number field. Its outer left edge is one pixel inside the track in that case.
inline constexpr RECT Clip_Menu_Grip_To_Track(RECT grip, LONG trackRight, bool showNumbers) noexcept
{
    const LONG bevelLeft = trackRight - (showNumbers ? 0 : 1);
    if (grip.right > bevelLeft) grip.right = bevelLeft;
    return grip;
}

bool Game_Menu_Enabled() noexcept;

// The game window thread owns these calls. A successful upload consumes the
// borrowed rows and optional 256-entry RGB565 palette before returning.
bool Menu_Grip_Ready(HWND dialog) noexcept;
bool Upload_Menu_Grip(HWND dialog, SIZE size, const void* pixels, unsigned pitch);
bool Menu_Number_Art_Ready(HWND dialog, const void* bitmaps) noexcept;
bool Upload_Menu_Number_Art(HWND dialog, const MenuNumberArt& art);
bool Set_Menu_Grip(HWND dialog, HWND control, MenuItem item, RECT area, int disabledAlpha);
// Omit pixels to move a retained track's grip. A cache miss needs the
// original local background, before the grip or either bevel is painted.
bool Set_Menu_Track(HWND dialog, HWND control, MenuItem item, POINT position,
    const MenuTrack& track, int disabledAlpha, const void* pixels = nullptr, unsigned pitch = 0);
bool Set_Menu_Decoration(HWND dialog, HWND control, RECT area, const std::uint8_t* indices,
    const std::uint16_t* palette);
void Remove_Game_Menu_Item(HWND window) noexcept;

// Supplied by the owner-draw implementation. The drop list and tooltip
// may be painted after an otherwise visible control.
HWND Active_Game_Menu(RECT (&occlusion)[2]) noexcept;

// Native SHP rows have a two-byte length including the header. Their zero
// tokens skip transparent pixels. The caller owns the trusted SHP resource.
inline bool Decode_Menu_Shp_Rows(const std::uint8_t* source, unsigned width, unsigned height,
    std::uint8_t* indices, bool clipTrailingSkip = false, size_t available = SIZE_MAX) noexcept
{
    for (unsigned y = 0; y < height; ++y) {
        if (available < 2) return false;
        const unsigned length = source[0] | (unsigned(source[1]) << 8);
        if (length < 2 || length > 2 + 2 * width || length > available) return false;
        available -= length;
        const auto* end = source + length;
        source += 2;
        unsigned x = 0;
        while (source != end) {
            const auto index = *source++;
            if (x == width) return false;
            if (index) {
                indices[x++] = index;
            } else {
                if (source == end) return false;
                unsigned skip = *source++;
                // FSALG.SHP includes a trailing transparent run one pixel
                // past the frame. RLEBlitTransXlat stops at the logical width.
                if (clipTrailingSkip && source == end && skip > width - x) skip = width - x;
                if (skip == 0 || skip > width - x) return false;
                std::memset(indices + x, 0, skip);
                x += skip;
            }
        }
        std::memset(indices + x, 0, width - x);
        indices += width;
    }
    return true;
}

} // namespace YR::Display
