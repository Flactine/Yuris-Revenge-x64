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

}

// Select both original rounding modes irrespective of the test host's CPU.
extern "C" bool __cdecl Detect_MMX_Availability()
{
    return useMmx;
}

int main()
{
    YR::Simd::Initialize("Auto");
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
