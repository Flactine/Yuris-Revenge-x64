// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "planes.h"
#include "raster.h"
#include "damage.h"

namespace YR::Simd {

template<unsigned short Value> std::size_t Avx(const unsigned short*, std::size_t) noexcept;
template<unsigned short Value> std::size_t Avx2(const unsigned short*, std::size_t) noexcept;
template<unsigned short Value> std::size_t Avx512(const unsigned short*, std::size_t) noexcept;

enum Backend : unsigned { SSE2, AVX, AVX2, AVX512, BackendCount };

struct Implementation {
    const char* name;
    Prefix depth;
    Prefix alpha;
    const RasterKernels* rows;
    RunKernel run;
    Match* match;
};

extern const Implementation implementations[BackendCount];

// Feature inputs are separated from CPUID for testing missing OS state and
// partial implementations without ever executing unsupported instructions.
constexpr unsigned Available(unsigned ecx1, unsigned ebx7, unsigned long long xcr0) noexcept
{
    unsigned mask = 1u << SSE2;
    // The VEX palette shuffle also needs the SSSE3 instruction subset.
    constexpr unsigned avxOs = (1u << 9) | (1u << 27) | (1u << 28);
    if ((ecx1 & avxOs) != avxOs || (xcr0 & 6) != 6) return mask;
    mask |= 1u << AVX;
    if (!(ebx7 & (1u << 5))) return mask;
    mask |= 1u << AVX2;
    // MSVC /arch:AVX512 may use F, DQ, CD, BW and VL.
    constexpr unsigned subsets = (1u << 16) | (1u << 17) | (1u << 28) | (1u << 30) | (1u << 31);
    if ((ebx7 & subsets) == subsets && (xcr0 & 0xe6) == 0xe6) mask |= 1u << AVX512;
    return mask;
}

unsigned HostMask() noexcept;
Backend Choose(const long long (&times)[BackendCount]) noexcept;

} // namespace YR::Simd
