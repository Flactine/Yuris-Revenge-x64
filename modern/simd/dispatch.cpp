// SPDX-License-Identifier: GPL-3.0-or-later
#include "dispatch.h"
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <intrin.h>
#include <memory>
#include <new>

namespace YR::Simd {

const Implementation implementations[BackendCount] = {
    {"SSE2", Sse2<0xffffu>, Sse2<127>, &rasterSse2, runSse2, matchSse2},
    {"AVX", Avx<0xffffu>, Avx<127>, &rasterAvx, runAvx, matchAvx},
    {"AVX2", Avx2<0xffffu>, Avx2<127>, &rasterAvx2, runAvx2, matchAvx2},
    {"AVX512", Avx512<0xffffu>, Avx512<127>, &rasterAvx512, runAvx512, matchAvx512}
};

constinit RunKernel findRun = runSse2;
constinit Match* matchRow = matchSse2;
constinit Match* matchLarge = matchSse2;
constinit PlaneKernels depth{Sse2<0xffffu>, Sse2<0xffffu>};
constinit PlaneKernels alpha{Sse2<127>, Sse2<127>};

unsigned HostMask() noexcept
{
    int regs[4]{};
    __cpuid(regs, 0);
    const auto highest = static_cast<unsigned>(regs[0]);
    if (highest < 1) return 1u << SSE2;
    __cpuid(regs, 1);
    const unsigned ecx1 = regs[2];
    if (!(ecx1 & (1u << 27))) return 1u << SSE2; // OSXSAVE guards XGETBV itself.
    const auto xcr0 = _xgetbv(0);
    if (highest < 7) return Available(ecx1, 0, xcr0);
    __cpuidex(regs, 7, 0);
    return Available(ecx1, regs[1], xcr0);
}

Backend Choose(const long long (&times)[BackendCount]) noexcept
{
    // A marginal win is often timer noise. Prefer the narrowest implementation
    // within 5% of the fastest valid median. Zero denotes an unavailable ISA.
    long long best = 0;
    for (auto t : times) {
        if (t > 0 && (!best || t < best)) best = t;
    }
    for (unsigned i = 0; i < BackendCount; ++i) {
        if (times[i] > 0 && times[i] <= best + best / 20) return static_cast<Backend>(i);
    }
    return SSE2;
}

namespace {
constexpr std::size_t rowWords = 2048;
constexpr std::size_t largeWords = 131072;

template<class Trial>
Backend Calibrate(unsigned mask, Trial trial) noexcept
{
    using Clock = std::chrono::steady_clock;
    constexpr unsigned rounds = 5;
    long long samples[BackendCount][rounds]{};
    long long medians[BackendCount]{};
    // Warm each candidate, then rotate the order to limit frequency bias.
    for (unsigned round = 0; round <= rounds; ++round) {
        for (unsigned i = 0; i < BackendCount; ++i) {
            const unsigned id = (round + i) % BackendCount;
            if (!(mask & (1u << id))) continue;
            const auto start = Clock::now();
            const bool valid = trial(implementations[id]);
            const auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - start);
            if (!valid) mask &= ~(1u << id);
            if (round) samples[id][round - 1] = elapsed.count();
        }
    }
    for (unsigned i = 0; i < BackendCount; ++i) {
        if (!(mask & (1u << i))) continue;
        std::sort(samples[i], samples[i] + rounds);
        medians[i] = samples[i][rounds / 2];
    }
    return Choose(medians);
}

Backend Measure(unsigned mask, Prefix Implementation::* field, const unsigned short* data,
    std::size_t size) noexcept
{
    const auto repeat = 4 * largeWords / size;
    return Calibrate(mask, [&](const Implementation& impl) {
        const auto scan = impl.*field;
        std::size_t total = 0;
        for (std::size_t n = 0; n < repeat; ++n) total += scan(data, size);
        return total == repeat * size;
    });
}

struct RowChoice {
    Backend tint, blend, replace, darken, copy8, copy16, glyph, shadow;
};

Backend MeasureMatch(unsigned mask, const unsigned short* data, bool large) noexcept
{
    // Reuse the plane calibration buffer. Alternate aligned and clipped rows.
    // Only packed images span many rows, so both streams have the same origin.
    const auto offset = ((64 - (reinterpret_cast<std::uintptr_t>(data) & 63)) & 63) / 2;
    const auto size = large ? largeWords / 2 - 64 : std::size_t{1920};
    const auto* a = data + offset;
    const auto* b = a + largeWords / 2;
    const auto repeat = largeWords / size;
    return Calibrate(mask, [&](const Implementation& impl) {
        std::size_t total = 0;
        for (std::size_t n = 0; n < repeat; ++n) {
            total += impl.match(a, b, size);
            total += impl.match(a + 1, b + (large ? 1 : 3), size);
        }
        return total == 2 * repeat * size;
    });
}

Backend MeasureChanges(unsigned mask) noexcept
{
    // Representative changed rows after the common prefix was skipped:
    // dense, untracked with a long clean suffix, and a small local edit.
    unsigned short before[1920]{}, after[1920]{};
    std::fill_n(after, 960, 1);
    return Calibrate(mask, [&](const Implementation& impl) {
        unsigned sum = 0;
        for (unsigned i = 0; i < 64; ++i) {
            sum += impl.run(before, after, 960, true).end;
            sum += impl.run(before, after + 943, 977, false).end;
            sum += impl.run(before, after + 943, 977, true).end;
        }
        return sum == 64 * (960 + 17 + 17);
    });
}

RowChoice MeasureRows(unsigned mask) noexcept
{
    // No game assets or simulation RNG. Measure a complete palette, a panel
    // fill and ordinary tile widths, including the non-vector tails.
    unsigned char rgb[768];
    bool flags[256];
    unsigned short dst[256]{};
    for (unsigned i = 0; i < 768; ++i) rgb[i] = static_cast<unsigned char>(i * 71);
    for (unsigned i = 0; i < 256; ++i) flags[i] = (i % 5) != 0;
    const auto tint = Calibrate(mask, [&](const Implementation& impl) {
        for (unsigned i = 0; i < 64; ++i)
            impl.rows->tint(rgb, dst, flags, {4096, 8192, 3584, 3072});
        return dst[0] == 0;
    });
    const auto blend = Calibrate(mask, [&](const Implementation& impl) {
        for (unsigned i = 0; i < 128; ++i) impl.rows->blend(dst, 192, 0x439a, 153);
        return true;
    });
    const auto stamp = [&](MaskKernel RasterKernels::* field) {
        return Calibrate(mask, [&](const Implementation& impl) {
            const auto fn = impl.rows->*field;
            for (unsigned i = 0; i < 256; ++i) {
                fn(dst, rgb, 60);
                fn(dst + 1, rgb + 1, 48);
            }
            return true;
        });
    };
    const auto copy = [&](CopyKernel RasterKernels::* field) {
        return Calibrate(mask, [&](const Implementation& impl) {
            const auto fn = impl.rows->*field;
            for (unsigned i = 0; i < 256; ++i) {
                fn(dst, rgb, 192, 0);
                fn(dst, rgb + 1, 87, 0);
            }
            return true;
        });
    };
    const auto glyph = Calibrate(mask, [&](const Implementation& impl) {
        const auto fn = impl.rows->glyph;
        for (unsigned i = 0; i < 128; ++i) {
            fn(dst, rgb, 12, 0xffe0);
            fn(dst + 1, rgb + 1, 22, 0x7bef);
            fn(dst, rgb, 64, 0x1234);
        }
        return true;
    });
    unsigned char image[160*96]{}, coverage[160*96]{};
    std::memset(coverage, 1, sizeof(coverage));
    const auto shadow = Calibrate(mask, [&](const Implementation& impl) {
        impl.rows->shadow(image, 160, 96, coverage);
        impl.rows->shadow(image, 137, 82, nullptr);
        return true;
    });
    return {tint, blend, stamp(&RasterKernels::replace), stamp(&RasterKernels::darken),
        copy(&RasterKernels::copy8), copy(&RasterKernels::copy16), glyph, shadow};
}
} // namespace

Selection Initialize(const char* mode) noexcept
{
    const auto mask = HostMask();
    Backend dr = SSE2, dl = SSE2, ar = SSE2, al = SSE2;
    RowChoice rows{};
    Backend changes = SSE2;
    Backend mr = SSE2, ml = SSE2;
    if (_stricmp(mode, "Auto") == 0) {
        if (mask != (1u << SSE2)) {
            rows = MeasureRows(mask);
            changes = MeasureChanges(mask);
            std::unique_ptr<unsigned short[]> data(new (std::nothrow) unsigned short[largeWords]);
            if (data) {
                std::fill_n(data.get(), largeWords, 0xffffu);
                dr = Measure(mask, &Implementation::depth, data.get(), rowWords);
                dl = Measure(mask, &Implementation::depth, data.get(), largeWords);
                std::fill_n(data.get(), largeWords, 127);
                ar = Measure(mask, &Implementation::alpha, data.get(), rowWords);
                al = Measure(mask, &Implementation::alpha, data.get(), largeWords);
                mr = MeasureMatch(mask, data.get(), false);
                ml = MeasureMatch(mask, data.get(), true);
            }
        }
    } else {
        for (unsigned i = 0; i < BackendCount; ++i) {
            if ((mask & (1u << i)) && _stricmp(mode, implementations[i].name) == 0) {
                dr = dl = ar = al = changes = mr = ml = static_cast<Backend>(i);
                rows = {dr, dr, dr, dr, dr, dr, dr, dr};
            }
        }
    }
    depth = {implementations[dr].depth, implementations[dl].depth};
    alpha = {implementations[ar].alpha, implementations[al].alpha};
    const auto& tint = implementations[rows.tint];
    const auto& blend = implementations[rows.blend];
    const auto& replace = implementations[rows.replace];
    const auto& darken = implementations[rows.darken];
    const auto& copy8 = implementations[rows.copy8];
    const auto& copy16 = implementations[rows.copy16];
    const auto& glyph = implementations[rows.glyph];
    findRun = implementations[changes].run;
    matchRow = implementations[mr].match;
    matchLarge = implementations[ml].match;
    raster = {tint.rows->tint, blend.rows->blend, replace.rows->replace, darken.rows->darken,
        copy8.rows->copy8, copy16.rows->copy16, glyph.rows->glyph, implementations[rows.shadow].rows->shadow};
    return {implementations[dr].name, implementations[dl].name, implementations[ar].name,
        implementations[al].name, tint.name, blend.name, replace.name, darken.name,
        copy8.name, copy16.name, glyph.name, implementations[changes].name,
        implementations[mr].name, implementations[ml].name, implementations[rows.shadow].name};
}

} // namespace YR::Simd
