// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Offline production-palette check; no window, game state or device is created.
#include "always.h"
#include "scheme.h"
#include "convert.h"
#include "lightcon.h"
#include "dsurface.h"
#include "fastmath.h"
#include <memory>
#include "palette_bank.h"
#include <array>
#include <cstdio>

#define RGB888_SCHEME_CHECK(x) do { if (!(x)) { std::fprintf(stderr, "scheme line %d: %s\n", __LINE__, #x); return false; } } while (false)

namespace Rgb888SchemeCheck {
unsigned Word(const RGBClass& c)
{
    return 0xff000000u | unsigned(c.Get_Red()) << 16 |
        unsigned(c.Get_Green()) << 8 | unsigned(c.Get_Blue());
}

// Independent sector formulation of the engine's integer HSV convention.
// Keep each division in the original order: rounding them together changes RGB.
unsigned ReferenceHSV(int h, int s, int v)
{
    const int sector = h * 6 / 255, f = h * 6 % 255;
    const unsigned p = v * (255 - s) / 255;
    const unsigned q = v * (255 - s * f / 255) / 255;
    const unsigned t = v * (255 - s * (255 - f) / 255) / 255;
    const unsigned colors[7][3] = {
        {unsigned(v), t, p}, {q, unsigned(v), p}, {p, unsigned(v), t},
        {p, q, unsigned(v)}, {t, p, unsigned(v)}, {unsigned(v), p, q},
        {unsigned(v), t, p}
    };
    return 0xff000000u | colors[sector][0] << 16 | colors[sector][1] << 8 | colors[sector][2];
}

// Frozen scheme.cpp baseline. Compare both production converter entry points
// against these original angles and an independent integer RGB formulation.
void LegacyRamp(const HSVClass& hsv, PaletteClass& pal)
{
    for (int i = 0; i != 16; ++i) {
        const double ca = i == 0 ? DEG_TO_RAD(360.0 / 32.0) :
            DEG_TO_RAD(20) + i * (14.0 * M_PI / (180.0 * 3.0));
        const double sa = DEG_TO_RAD(50) + i * (8.0 * M_PI / (180.0 * 3.0));
        const int sat = int(fastmath::sin(sa) * hsv.Get_Saturation());
        const int val = int(fastmath::cos(ca) * hsv.Get_Value());
        // Compare conversion independently, rather than calling HSV->RGB here.
        const unsigned rgb = ReferenceHSV(hsv.Get_Hue(), sat, val);
        pal[16 + i] = RGBClass(rgb >> 16, rgb >> 8, rgb);
    }
}

bool CheckPalette(const PaletteClass& base, DSurface& target)
{
    using namespace YR::Display;
    PaletteClass actual, expected;
    auto& bank = *PaletteBank888::Active();
    // Hue boundaries, desaturated/black endpoints, and ordinary faction hues.
    const HSVClass colors[] = {{0,255,255}, {21,200,210}, {42,255,255},
        {85,255,255}, {127,255,255}, {170,255,255}, {212,255,255},
        {254,255,255}, {255,255,255}, {73,0,255}, {93,255,0}, {157,1,1}};
    for (const auto& color : colors) {
        expected = base;
        LegacyRamp(color, expected);
        // Reuse the same destination and row across all faction replacements.
        HSVClass hsv = color;
        std::unique_ptr<ConvertClass> normal(Build_Converter(hsv, base, base, target, &actual));
        RGB888_SCHEME_CHECK(normal && normal->Bytes_Per_Pixel() == 2);
        for (int i = 0; i != 256; ++i) RGB888_SCHEME_CHECK(Word(actual[i]) == Word(expected[i]));
        const auto row = bank.Lookup(normal->Get_Translate_Table(), 256).pixels;
        RGB888_SCHEME_CHECK(row.size() == 256);
        for (int index = 0; index != 256; ++index) {
            RGB888_SCHEME_CHECK(row[index].word == Word(expected[index]));
            if (index < 16 || index >= 32) RGB888_SCHEME_CHECK(row[index].word == Word(base[index]));
        }
        std::array<bool,256> mask;
        mask.fill(true);
        for (int levels : {1, 53}) {
            std::unique_ptr<ConvertClass> light(Build_Light_Converter(hsv, base, base,
                &actual, target, levels, 1000, 1000, 1000, mask.data()));
            RGB888_SCHEME_CHECK(light && light->Bytes_Per_Pixel() == 2);
            for (int i = 0; i != 256; ++i) RGB888_SCHEME_CHECK(Word(actual[i]) == Word(expected[i]));
            const auto neutral = bank.Lookup(light->Get_Translate_Table(), 256);
            RGB888_SCHEME_CHECK(neutral.pixels.size() == 256 && neutral.pixels[0].word == 0);
            const auto* first = light->Get_Bloom_Table() - levels * 256;
            const auto table = bank.Lookup(first, levels * 256);
            RGB888_SCHEME_CHECK(table.pixels.size() == levels * 256);
            for (int i = 1; i < 256; ++i) {
                if (neutral.pixels[i].word != Word(expected[i])) {
                    std::fprintf(stderr, "light levels=%d index=%d expected=%08X got=%08X legacy=%04X\n",
                        levels, i, Word(expected[i]), neutral.pixels[i].word, light->Convert_Pixel(i));
                    return false;
                }
            }
            for (int level = 0; level < levels; ++level) {
                const int scale = levels == 1 ? 65536 : 131072 * level / (levels - 1);
                for (int i = 0; i < 256; ++i) {
                    const auto& c = expected[i];
                    const auto channel = [scale](int v) { return (std::min)(255, v * scale / 65536); };
                    const auto expectedWord = !i ? 0u : 0xff000000u | unsigned(channel(c.Get_Red())) << 16 |
                        unsigned(channel(c.Get_Green())) << 8 | unsigned(channel(c.Get_Blue()));
                    RGB888_SCHEME_CHECK(table.pixels[level * 256 + i].word == expectedWord);
                }
            }
        }
    }
    // Replace the entire base too: old non-remap entries must not survive.
    PaletteClass replacement;
    for (int i = 0; i != 256; ++i) replacement[i] = RGBClass(17, 41, 9);
    HSVClass replacementHSV = colors[0];
    std::unique_ptr<ConvertClass> changed(Build_Converter(replacementHSV, replacement, replacement, target, &actual));
    RGB888_SCHEME_CHECK(changed);
    const auto row = bank.Lookup(changed->Get_Translate_Table(), 256).pixels;
    RGB888_SCHEME_CHECK(row.size() == 256);
    RGB888_SCHEME_CHECK(row[0].word == 0xff112909u && row[255].word == 0xff112909u);
    return true;
}
}

bool CheckRgb888Schemes(DSurface& target)
{
    using namespace Rgb888SchemeCheck;

    // Exhaust every hue with representative saturation/value boundaries.
    for (int h = 0; h < 256; ++h)
        for (int s : {0,1,127,254,255})
            for (int v : {0,1,127,254,255})
                RGB888_SCHEME_CHECK(Word(static_cast<RGBClass>(HSVClass(h,s,v))) == ReferenceHSV(h,s,v));

    PaletteClass rgb;
    for (int i = 0; i != 256; ++i) rgb[i] = RGBClass(i, (i * 7 + 1) & 255, (i * 13 + 3) & 255);
    rgb[0] = RGBClass(0,0,0); // Visible black is retained by the table.
    rgb[1] = RGBClass(16,40,8);
    rgb[2] = RGBClass(17,41,9); // Equal 565, distinct RGB888 source low bits.
    RGB888_SCHEME_CHECK(CheckPalette(rgb, target));
    std::array<YR::Display::BGRA8,256> row;
    RGB888_SCHEME_CHECK(YR::Display::RemapRow888(rgb, row, 0, 1));
    RGB888_SCHEME_CHECK(row[1].word != row[2].word);
    RGB888_SCHEME_CHECK((row[1].Color().LegacyPixel<5,6,5>() == row[2].Color().LegacyPixel<5,6,5>()));

    // Real binary PaletteClass constructor, then SchemeLibrary::Generate's
    // six-bit PAL expansion. FileSystem lookup, theater selection and cache
    // replacement are outside this fixture, not mocked as successful.
    std::array<unsigned char,768> binary;
    for (int i = 0; i != 768; ++i) binary[i] = (i * 11 + 7) & 63;
    PaletteClass custom(binary.data());
    for (int i = 0; i != 256; ++i) {
        RGB888_SCHEME_CHECK(custom[i].Get_Red() == binary[i*3]);
        RGB888_SCHEME_CHECK(custom[i].Get_Green() == binary[i*3+1]);
        RGB888_SCHEME_CHECK(custom[i].Get_Blue() == binary[i*3+2]);
        custom[i] = RGBClass(custom[i].Get_Red() << 2, custom[i].Get_Green() << 2, custom[i].Get_Blue() << 2);
    }
    RGB888_SCHEME_CHECK(CheckPalette(custom, target));
    std::puts("RGB888 scheme: HSV sectors, both production converters, 16 slots, source low bits, faction/base replacement and custom PAL payload passed");
    return true;
}
#undef RGB888_SCHEME_CHECK
