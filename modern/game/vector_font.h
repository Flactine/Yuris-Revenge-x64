// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

namespace YR::Text {
struct Glyph {
    unsigned char width;
    const unsigned char* alpha;
};

// On the UI thread. Returned pixels are borrowed until cache eviction.
// The queue and page/menu capture paths snapshot them synchronously.
bool Open(const wchar_t* family, const wchar_t* file, unsigned faceIndex, unsigned weight, bool legacyWidths = false);
void Configure();
void Close();
const Glyph* Lookup(wchar_t ch, int legacyWidth, int height);

inline unsigned short Blend565(unsigned dst, unsigned ink, unsigned alpha)
{
    // Round each channel independently. 0 and 255 preserve both endpoints.
    const auto channel = [&](unsigned shift, unsigned mask) {
        return ((((ink >> shift) & mask) * alpha + ((dst >> shift) & mask) * (255 - alpha) + 127) / 255) << shift;
    };
    return static_cast<unsigned short>(channel(11, 31) | channel(5, 63) | channel(0, 31));
}
}
