// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "dx11_cursor_view.h"
#include <cstring>

namespace YR::Display {
// Small, fixed storage for the cursor shown with this frame. Both SHP pixels
// and palette tables may be edited in place as soon as the mouse lock drops.
class CursorFrame {
    static constexpr unsigned MaxPixels = 256u * 256u;
    unsigned char indices[MaxPixels];
    unsigned short palette[256];
    BGRA8 colors[256];
    CursorView image{};
public:
    CursorFrame() = default;
    CursorFrame(const CursorFrame&) = delete;
    CursorFrame& operator=(const CursorFrame&) = delete;
    bool Capture(const CursorView& cursor) noexcept
    {
        image = {};
        if (!cursor.indices || !cursor.palette || !cursor.width || !cursor.height) return true;
        if (cursor.width > MaxPixels / cursor.height) return false;
        std::memcpy(indices, cursor.indices, cursor.width * cursor.height);
        std::memcpy(palette, cursor.palette, sizeof(palette));
        image = {cursor.x, cursor.y, cursor.width, cursor.height, indices, palette};
        if (cursor.colors.size() == 256) {
            std::memcpy(colors, cursor.colors.data(), sizeof(colors));
            image.colors = colors;
        }
        return true;
    }
    const CursorView& View() const noexcept { return image; }
};
}
