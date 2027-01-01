// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "../simd/raster.h"
#include <string>
class BitFont;

namespace YR::Text {
struct Glyph {
    unsigned char width;
    const unsigned char* alpha;
    int height{};
};

// On the UI thread. Returned pixels are borrowed until cache eviction.
// The queue and page/menu capture paths snapshot them synchronously.
bool Open(const wchar_t* family, const wchar_t* file, unsigned faceIndex, unsigned weight, bool legacyWidths = false);
struct LegacyOptions {
    std::wstring file;
    int pixels{}, digitTracking{};
    int creditPixels{11}, creditOffset{};
    bool menu{}, tipBox{}, brief{};
    int briefWidth{620}, briefLine{130}, briefTrack{2};
    bool proportional{true}, mark{true};
};
const LegacyOptions* Legacy();
enum class LayoutRole { Normal, Counter, Brief, Menu, FormattedPanel };
struct LayoutScope {
    LayoutRole previous;
    explicit LayoutScope(LayoutRole role);
    ~LayoutScope();
};
int CounterY(int y);
void Configure(const LegacyOptions* fallback = nullptr);
void Close();
bool Enabled();
// Bitmap text can use the layout engine without a DirectWrite face.
bool RichTextEnabled();
bool HasPrivateFile();
void CompileCsf(std::wstring& text);
// The font must already hold the target lock for this text pass.
void FillTextRect(BitFont& face, int x, int y, int width, int height, unsigned short color);
bool Measure(BitFont& face, const wchar_t* text, int* width, int* height, int wrap);
int Fit(BitFont& face, const wchar_t* text, int width, int limit, bool wrap);
int Paint(BitFont& face, const wchar_t* text, int x, int y, int width, int height,
    int align, int count, int fade, bool single);
extern thread_local bool shadowPass;
const Glyph* Lookup(wchar_t ch, int legacyWidth, int height);

inline unsigned short Blend565(unsigned dst, unsigned ink, unsigned alpha)
{
    // Round each channel independently. 0 and 255 preserve both endpoints.
    const auto channel = [&](unsigned shift, unsigned mask) {
        return ((((ink >> shift) & mask) * alpha + ((dst >> shift) & mask) * (255 - alpha) + 127) / 255) << shift;
    };
    return static_cast<unsigned short>(channel(11, 31) | channel(5, 63) | channel(0, 31));
}

// Only the retained tooltip opts in. Its right half stores a coverage word
// per color pixel. An untouched word is the fill key, so ordinary bitmap
// art and opaque runs in the left half still work without a second pass.
struct TooltipGlyphScope {
    static inline thread_local unsigned short* target{};
    unsigned short* previous = target;
    explicit TooltipGlyphScope(unsigned short* buffer) { target = buffer; }
    ~TooltipGlyphScope() { target = previous; }
    TooltipGlyphScope(const TooltipGlyphScope&) = delete;

    static void Write(unsigned short* dst, unsigned short* mask, const unsigned char* src,
        int count, unsigned short ink)
    {
        // Only visited on a tooltip cache miss, over the same clipped span
        // that would otherwise be blended with the key. Preserve bold overlap.
        for (int x = 0; x < count; ++x) {
            const unsigned a = src[x];
            if (!a) continue;
            const unsigned old = mask[x] <= 255 ? mask[x] : (dst[x] == 0xf81f ? 0u : 255u);
            const unsigned combined = a + (old * (255 - a) + 127) / 255;
            dst[x] = !old || dst[x] == ink ? ink : Blend565(dst[x], ink, (a * 255 + combined / 2) / combined);
            mask[x] = static_cast<unsigned short>(combined);
        }
    }
};

inline void BlendGlyphRow(unsigned short* dst, const unsigned char* coverage, int count, unsigned ink)
{
    if (count >= 8 && Simd::raster.glyph)
        return Simd::raster.glyph(dst, coverage, count, static_cast<unsigned short>(ink));
    for (int x = 0; x < count; ++x) dst[x] = Blend565(dst[x], ink, coverage[x]);
}
}
