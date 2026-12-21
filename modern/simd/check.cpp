// SPDX-License-Identifier: GPL-3.0-or-later
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include "dispatch.h"
#include "display/building_shadow.h"
#include "display/lighting_controls.h"
#include "game/vector_font.h"
#include "display/scene_plane_damage.h"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

using namespace YR::Simd;

namespace {

void Require(bool pass, int line)
{
    if (!pass) {
        std::fprintf(stderr, "SIMD check failed at line %d\n", line);
        std::exit(1);
    }
}
#define CHECK(expr) Require((expr), __LINE__)

void CheckSelection()
{
    constexpr unsigned all = ~0u;
    static_assert(Available(all, all, 0xe7) == 15);
    static_assert(Available(all & ~(1u << 9), all, 0xe7) == 1);
    static_assert(Available(all & ~(1u << 27), all, 0xe7) == 1);
    static_assert(Available(all & ~(1u << 28), all, 0xe7) == 1);
    static_assert(Available(all, all, 3) == 1);
    static_assert(Available(all, 0, 7) == 3);
    static_assert(Available(all, all, 7) == 7);
    for (auto bit : {5, 6, 7}) CHECK(Available(all, all, 0xe7 & ~(1u << bit)) == 7);
    for (auto bit : {16, 17, 28, 30, 31}) CHECK(Available(all, all & ~(1u << bit), 0xe7) == 7);
    CHECK(Choose({0, 0, 0, 0}) == SSE2);
    CHECK(Choose({105, 0, 101, 100}) == SSE2);
    CHECK(Choose({200, 100, 120, 130}) == AVX);
    CHECK(Choose({200, 150, 100, 0}) == AVX2);
    CHECK(Choose({106, 0, 110, 100}) == AVX512);
    CHECK(depth.row == Sse2<0xffffu> && alpha.large == Sse2<127>);
    Initialize("invalid");
    CHECK(depth.large == Sse2<0xffffu> && alpha.row == Sse2<127>);
}

template<unsigned short Value>
void CheckPlane(unsigned short* end, Prefix kernel)
{
    // End exactly at an inaccessible page. Start at every word alignment.
    for (std::size_t n = 0; n <= 576; ++n) {
        auto* data = end - n;
        std::fill_n(data, n, Value);
        CHECK(kernel(data, n) == n);
        CHECK(PlanePrefix<Value>(data, n) == n);
        for (std::size_t i = 0; i < n; ++i) {
            data[i] ^= static_cast<unsigned short>(1u << ((n + i) % 16));
            const auto expected = i < n / 32 * 32 ? i / 32 * 32 : i;
            CHECK(kernel(data, n) == expected);
            CHECK(PlanePrefix<Value>(data, n) == expected);
            data[i] = Value;
        }
    }
    for (const auto n : {1919, 1920, 2048, 16383, 16384, 16385, 131072}) {
        auto* data = end - n;
        std::fill_n(data, n, Value);
        CHECK(PlanePrefix<Value>(data, n) == n);
        data[n - 1] ^= 1;
        CHECK(PlanePrefix<Value>(data, n) == std::size_t(n % 32 ? n - 1 : n - 32));
        data[63] ^= 2;
        CHECK(PlanePrefix<Value>(data, n) == 32);
    }
}

#include "raster_check.inl"
#include "damage_check.inl"
#include "match_check.inl"
#include "shadow_check.inl"

void CheckKernels()
{
    constexpr std::size_t bytes = 262144;
    auto* p = static_cast<unsigned char*>(VirtualAlloc(nullptr, bytes + 3 * 65536, MEM_RESERVE, PAGE_NOACCESS));
    CHECK(p && VirtualAlloc(p, bytes, MEM_COMMIT, PAGE_READWRITE));
    auto* source = p + bytes + 65536;
    CHECK(VirtualAlloc(source, 65536, MEM_COMMIT, PAGE_READWRITE));
    auto* end = reinterpret_cast<unsigned short*>(p + bytes);
    const auto mask = HostMask();
    for (unsigned id = 0; id < BackendCount; ++id) {
        Initialize(implementations[id].name);
        const auto& active = implementations[(mask & (1u << id)) ? id : SSE2];
        CHECK(depth.row == active.depth && depth.large == active.depth);
        CHECK(alpha.row == active.alpha && alpha.large == active.alpha);
        CHECK(raster.tint == active.rows->tint && raster.blend == active.rows->blend);
        CHECK(raster.replace == active.rows->replace && raster.darken == active.rows->darken);
        CHECK(raster.copy8 == active.rows->copy8 && raster.copy16 == active.rows->copy16);
        CHECK(raster.glyph == active.rows->glyph);
        CHECK(raster.shadow == active.rows->shadow);
        CheckShadows(p+bytes,source+65536);
        CHECK(findRun == active.run);
        CHECK(matchRow == active.match && matchLarge == active.match);
        if (!(mask & (1u << id))) continue;
        CheckPlane<0xffffu>(end, active.depth);
        CheckPlane<127>(end, active.alpha);
        CheckRaster(end, source + 65536);
        CheckChanges(end, reinterpret_cast<unsigned short*>(source + 65536));
        CheckMatch(end, reinterpret_cast<unsigned short*>(source + 65536), active.match);
        std::printf("%s passed\n", active.name);
    }
    CHECK(VirtualFree(p, 0, MEM_RELEASE));
}

template<unsigned short Value, bool dispatch>
__declspec(noinline) std::size_t Probe(const unsigned short* data, std::size_t n) noexcept
{
    if constexpr (dispatch) return PlanePrefix<Value>(data, n);
    return Sse2<Value>(data, n);
}

template<unsigned short Value>
void Benchmark(std::size_t count, bool dirty = false)
{
    using Clock = std::chrono::steady_clock;
    std::vector<unsigned short> pixels(count, Value);
    if (dirty) pixels.front() ^= 1;
    const std::size_t repeat = dirty ? 200000 : (std::max)(std::size_t{4}, 8388608 / count);
    constexpr Prefix functions[] = {Probe<Value, false>, Probe<Value, true>};
    double elapsed[2][9]{};
    for (unsigned round = 0; round < 10; ++round) {
        for (unsigned i = 0; i < 2; ++i) {
            const unsigned id = (round + i) % 2;
            const auto fn = functions[id];
            std::size_t sum = 0;
            const auto start = Clock::now();
            for (std::size_t j = 0; j < repeat; ++j) sum += fn(pixels.data(), count);
            const auto duration = Clock::now() - start;
            CHECK(sum == (dirty ? 0 : repeat * count));
            if (round) elapsed[id][round - 1] = std::chrono::duration<double, std::nano>(duration).count() / repeat;
        }
    }
    for (auto& times : elapsed) std::sort(times, times + 9);
    std::printf("%s %7zu %s SSE2=%9.2f ns Auto=%9.2f ns\n",
        Value == 127 ? "alpha" : "depth", count, dirty ? "dirty" : "clear", elapsed[0][4], elapsed[1][4]);
}

} // namespace

int main(int argc, char** argv)
{
    CheckSchedule();
    CheckSelection();
    CheckKernels();
    const auto start = std::chrono::steady_clock::now();
    const auto s = Initialize("Auto");
    const auto elapsed = std::chrono::steady_clock::now() - start;
    std::printf("Auto depth=%s/%s alpha=%s/%s startup=%.3f ms\n", s.depthRow, s.depthLarge,
        s.alphaRow, s.alphaLarge, std::chrono::duration<double, std::milli>(elapsed).count());
    std::printf("Auto shadow=%s\n", s.shadow);
    if (argc == 2 && std::strcmp(argv[1], "--bench-match") == 0) {
        std::printf("Match row=%s large=%s, ns/call\n", s.matchRow, s.matchLarge);
        for (auto i : {0u, 17u, 900u, 1920u}) BenchmarkMatch(1920, i);
        BenchmarkMatch(1920, 1920, 3);
        BenchmarkMatch(65536, 65536);
        BenchmarkMatch(1920 * 1080, 1920 * 1080);
    }
    if (argc == 2 && std::strcmp(argv[1], "--bench-damage") == 0) {
        BenchmarkChanges(s.changes);
        std::printf("Match row=%s large=%s\n", s.matchRow, s.matchLarge);
    }
    if (argc == 2 && std::strcmp(argv[1], "--bench") == 0) {
        std::printf("Auto tint=%s blend=%s shroud=%s fog=%s\n", s.tint, s.blend, s.replace, s.darken);
        BenchmarkRaster("Reference", reference);
        std::printf("Auto copy8=%s copy16=%s glyph=%s\n", s.copy8, s.copy16, s.glyph);
        for (unsigned id = 0; id < BackendCount; ++id) {
            if (HostMask() & (1u << id)) BenchmarkRaster(implementations[id].name, *implementations[id].rows);
        }
        BenchmarkRaster("Auto", raster);
        for (auto n : {32, 256, 512, 1920, 2048, 131072, 1920 * 1080}) {
            Benchmark<0xffffu>(n);
            Benchmark<127>(n);
        }
        Benchmark<0xffffu>(2048, true);
        Benchmark<127>(2048, true);
    }
    return 0;
}
