// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "bitfont.h"
#include <algorithm>

namespace YR::Check {
// Minimal glyphs for the real sidebar and observer text paths without a mix file.
struct OverlayFont : BitFont {
    unsigned short symbols[128]{};
    unsigned char masks[2][6]{{3, 0xe0, 0x20, 0xe0, 0x80, 0xe0}, {2, 0, 0, 0, 0, 0}};
    InternalData data{3, 1, 5, 6, 2, 6, symbols, reinterpret_cast<char*>(masks), 2};

    OverlayFont() : BitFont("fixture-no-font.fnt")
    {
        std::fill_n(symbols, 128, 1);
        symbols[' '] = 2;
        InternalPTR = &data;
        field_18 = data.Stride;
        field_1C = data.Lines;
        Make_Missing_Char();
    }
    ~OverlayFont() override { InternalPTR = nullptr; }
};
} // namespace YR::Check
