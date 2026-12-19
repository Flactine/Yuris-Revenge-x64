// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <span>

class DSurface;
namespace YR::Display {

// Kaleidoscope's single-frame sidebar pieces, in unscaled art pixels.
struct SidebarPiece {
    const char* name;
    int x, y, width, height;
};
inline constexpr SidebarPiece GridPieces[] = {
    {"grid_left", 0, 0, 22, 50}, {"grid_cell", 22, 0, 60, 50},
    {"grid_last", 82, 0, 60, 50}, {"grid_right", 142, 0, 26, 50}
};
inline constexpr SidebarPiece SupportPieces[] = {
    {"support_left", 0, 50, 84, 24}, {"support_tile", 84, 50, 60, 24},
    {"support_right", 144, 50, 84, 24}
};

// All frames of an optional button/radar animation must be safe to draw.
// This runs once on a skin change, never on a frame change. RLE row lengths
// include the two-byte length prefix and cannot be checked from headers alone.
inline bool ValidSidebarArt(std::span<const unsigned char> bytes)
{
    if (bytes.size() < 32 || bytes.size() > 1024 * 1024) return false;
    auto word = [&](size_t p) { return bytes[p] | (int(bytes[p + 1]) << 8); };
    const int width = word(2), height = word(4), count = word(6);
    const size_t first = 8 + 24 * count;
    if (word(0) || !count || count > 128 || first > bytes.size() ||
        uint64_t(width) * height * count > 8 * 1024 * 1024) return false;
    for (size_t frame = 8; frame < first; frame += 24) {
        const int w = word(frame+4), h = word(frame+6);
        if (!w || !h || word(frame) + w > width || word(frame+2) + h > height) return false;
        size_t p = word(frame+20) | (size_t(word(frame+22)) << 16);
        if (p < first || p >= bytes.size()) return false;
        if (!(bytes[frame+8] & 2)) {
            if (p + size_t(w) * h > bytes.size()) return false;
            continue;
        }
        for (int y = 0; y < h; ++y) {
            if (p + 2 > bytes.size()) return false;
            const size_t end = p + word(p);
            p += 2;
            if (end <= p || end > bytes.size()) return false;
            int x = 0;
            while (p < end) {
                if (bytes[p++]) ++x;
                else {
                    if (p == end || !bytes[p]) return false;
                    x += bytes[p++];
                }
            }
            if (x != w) return false;
        }
    }
    return true;
}

inline bool ValidSidebarPiece(std::span<const unsigned char> bytes, const SidebarPiece& piece)
{
    return bytes.size() >= 32 && bytes.size() <= 65536 && bytes[6] == 1 && !bytes[7] &&
        bytes[2] + 256 * bytes[3] == piece.width && bytes[4] + 256 * bytes[5] == piece.height &&
        ValidSidebarArt(bytes);
}

inline bool ValidSidebarToggle(std::span<const unsigned char> bytes)
{
    return bytes.size() >= 104 && bytes.size() <= 65536 &&
        bytes[2] == 48 && !bytes[3] && bytes[4] == 20 && !bytes[5] &&
        bytes[6] == 4 && !bytes[7] && ValidSidebarArt(bytes);
}
DSurface* Sidebar_Module_Atlas(int pitch);
bool Sidebar_Custom_Supports(int pitch);
bool Draw_Sidebar_Grip(DSurface& dst, bool pressed);
struct BuildGrid;
bool Draw_Sidebar_Categories(DSurface& dst, const BuildGrid& grid, int y);
void Reset_Sidebar_Modules() noexcept;
} // namespace YR::Display
