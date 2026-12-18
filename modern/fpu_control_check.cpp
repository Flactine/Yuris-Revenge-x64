// SPDX-License-Identifier: GPL-3.0-or-later
#include <cstdio>
#include <initializer_list>
#include <xmmintrin.h>
#include "simulation_fp.h"

extern "C" {
int FPU_FLAG = 0;
void set_control_word();
unsigned short Read_X87_Control();
void Write_X87_Control(unsigned short value);
}

int main()
{
    const auto original = Read_X87_Control();
    const auto mxcsr = _mm_getcsr();
    bool passed = true;
    // Exercise every rounding mode and every defined x87 precision mode.
    // Keep exceptions masked while changing precision/rounding in this test.
    for (unsigned precision : {0u, 2u, 3u}) {
        for (unsigned rounding = 0; rounding != 4; ++rounding) {
            const auto requested = static_cast<unsigned short>(
                (original & ~0x0f00u) | 0x003fu | (precision << 8) | (rounding << 10));
            Write_X87_Control(requested);
            const auto expected = Read_X87_Control();
            FPU_FLAG = -1;
            set_control_word();
            if (expected != requested || FPU_FLAG != static_cast<int>(expected) ||
                Read_X87_Control() != expected || _mm_getcsr() != mxcsr) {
                std::fprintf(stderr, "Control-word snapshot mismatch: precision=%u rounding=%u\n",
                             precision, rounding);
                passed = false;
            }
        }
    }
    Write_X87_Control(original);
    if (Read_X87_Control() != original) return 1;
    // Exercise each rounding mode, with and without the two denormal flags.
    // Retain a nonzero sticky flag to detect an unconditional MXCSR reset.
    for (unsigned mode = 0; mode < 16; ++mode) {
        const unsigned rounding = (mode & 3u) << 13;
        const unsigned ftz = (mode & 4u) ? _MM_FLUSH_ZERO_ON : 0u;
        const unsigned daz = (mode & 8u) ? 0x0040u : 0u;
        _mm_setcsr(0x1fa0u | rounding | ftz | daz);
        YR::RestoreSimulationFP();
        if (_mm_getcsr() != 0x7fa0u || Read_X87_Control() != original) passed = false;
    }
    _mm_setcsr(mxcsr);
    if (!passed) return 1;
    std::puts("simulation SSE controls: 16 states restored without changing sticky flags or x87");
    std::puts("x87 control word: 12 snapshots matched; x87 and SSE state preserved");
    return 0;
}
