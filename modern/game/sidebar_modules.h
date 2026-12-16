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

// Check the complete one-frame payload before handing it to the SHP drawer.
// RLE row lengths include the two-byte length prefix.
inline bool ValidSidebarPiece(std::span<const unsigned char> bytes, const SidebarPiece& piece)
{
    if (bytes.size() < 32 || bytes.size() > 65536) return false;
    auto word = [&](size_t p) { return bytes[p] | (int(bytes[p + 1]) << 8); };
    if (word(0) || word(2) != piece.width || word(4) != piece.height || word(6) != 1) return false;
    const int w = word(12), h = word(14);
    if (!w || !h || word(8) + w > piece.width || word(10) + h > piece.height || word(30)) return false;
    size_t p = word(28);
    if (p < 32 || p >= bytes.size()) return false;
    if (!(bytes[16] & 2)) return p + w * h <= bytes.size();
    // Once per load, at most 50 short rows. A header alone cannot check
    // the run boundaries that the native blitter will consume.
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
    return true;
}

DSurface* Sidebar_Module_Atlas(int pitch);
void Reset_Sidebar_Modules() noexcept;
} // namespace YR::Display
