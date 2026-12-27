// SPDX-License-Identifier: GPL-3.0-or-later
#include "palette_tint.h"
#include "simd/planes.h"

#include <array>
#include <cstddef>
#include <cstdio>

#include "palette.h"

namespace {

bool useMmx;

struct FormatFixture {
    const char* name;
    decltype(&Adjust_Color_555) adjust;
    unsigned short scalarTinted;
    unsigned short mmxTinted;
    unsigned short untinted;
    unsigned short scalarLast;
    unsigned short mmxLast;
};

constexpr FormatFixture formats[] = {
    {"555", Adjust_Color_555, 0x7FFF, 0x7BE0, 0x050F, 0x7FFF, 0x7FE0},
    {"556", Adjust_Color_556, 0xFFFF, 0xF7C0, 0x0A1F, 0xFFFF, 0xFFC0},
    {"565", Adjust_Color_565, 0xFFFF, 0xF7E0, 0x0A0F, 0xFFFF, 0xFFE0},
    {"655", Adjust_Color_655, 0xFBFF, 0xF7E0, 0x090F, 0xFFFF, 0xFFE0},
};

bool Check888()
{
    using namespace YR::Display;
    PaletteClass palette;
    std::array<BGRA8, 256> row{};
    std::array<bool, 256> mask{};

    for (int i = 0; i < 256; ++i) {
        palette[i] = RGBClass(i, i, i);
        mask[i] = i % 2 == 1;
    }
    if (RemapRow888(palette, row, 0, 0) || RemapRow888(palette, row, -1, 3) ||
        RemapRow888(palette, row, 3, 3)) return false;
    for (int levels : {1, 3, 32, 53}) {
        for (int level = 0; level < levels; ++level) {
            if (!RemapRow888(palette, row, level, levels)) return false;
            const int factor = levels == 1 ? 65536 : 131072 * level / (levels - 1);
            for (int i = 0; i < 256; ++i) {
                const int scaled = i * factor / 65536;
                const unsigned gray = scaled > 255 ? 255 : scaled;
                if (row[i].word != 0xff000000u + gray * 0x010101u) return false;
            }
        }
    }
    // Dark grass: both entries collapse to the same 565 pixel.
    palette[0] = RGBClass(255, 0, 0);
    palette[1] = RGBClass(16, 40, 8);
    palette[2] = RGBClass(17, 41, 9);
    palette[3] = RGBClass(0, 0, 0);
    if (!RemapRow888(palette, row, 1, 3) || row[0].word != 0xffff0000u ||
        row[1].word != 0xff102808u || row[2].word != 0xff112909u ||
        row[1].Color().LegacyPixel<5,6,5>() != row[2].Color().LegacyPixel<5,6,5>()) return false;
    for (bool mmx : {false, true}) {
        useMmx = mmx;
        TintRow888(palette, row, 65012, 131072, -1, 32768, mask);
        if (row[0].word || row[1].word != 0xff0f5000u ||
            row[2].word != 0xff081404u || row[3].word != 0xff000000u) return false;
        for (int i = 4; i < 256; ++i) {
            const unsigned r = i * 65012 / 65536;
            const unsigned g = i >= 128 ? 255 : 2 * i;
            const unsigned expected = mask[i] ? (r << 16) | (g << 8) : (i / 2) * 0x010101u;
            if (row[i].word != (0xff000000u | expected)) return false;
        }
    }
    return true;
}

}

// Select both original rounding modes irrespective of the test host's CPU.
extern "C" bool __cdecl Detect_MMX_Availability()
{
    return useMmx;
}

int main()
{
    YR::Simd::Initialize("Auto");
    if (!Check888()) {
        std::fprintf(stderr, "Unexpected RGB888 remap or tint row\n");
        return 1;
    }
    PaletteClass palette;
    palette[0] = RGBClass(255, 255, 255);
    palette[1] = RGBClass(250, 160, 16);
    palette[2] = RGBClass(17, 129, 255);
    palette[255] = RGBClass(255, 255, 255);

    std::array<bool, PaletteClass::COLOR_COUNT> mask{};
    mask[0] = mask[1] = mask[255] = true;

    constexpr unsigned short guard = 0xAAAA;
    std::array<unsigned short, PaletteClass::COLOR_COUNT + 2> buffer;
    auto* row = buffer.data() + 1;
    for (bool mmx : {false, true}) {
        useMmx = mmx;
        for (const auto& format : formats) {
            buffer.fill(guard);
            format.adjust(&palette, row, 65012, 0x20000, -1, 0x8000, mask.data());

            decltype(buffer) expected{};
            expected.front() = expected.back() = guard;
            auto* expectedRow = expected.data() + 1;
            expectedRow[1] = mmx ? format.mmxTinted : format.scalarTinted;
            expectedRow[2] = format.untinted;
            expectedRow[255] = mmx ? format.mmxLast : format.scalarLast;
            for (std::size_t i = 0; i < buffer.size(); ++i) {
                if (buffer[i] != expected[i]) {
                    std::fprintf(stderr, "RGB%s %s buffer[%zu]: expected %04X, got %04X\n",
                        format.name, mmx ? "MMX" : "scalar", i,
                        static_cast<unsigned>(expected[i]), static_cast<unsigned>(buffer[i]));
                    return 1;
                }
            }
        }
    }
}
