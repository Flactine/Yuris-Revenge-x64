// SPDX-License-Identifier: GPL-3.0-or-later
// check_pending_replay_cost.ps1 builds independent probe and uninstrumented binaries.
#define INCLUDE_COM
#include "always.h"
#include "dialog.h"
#include "geometry.h"
#include "msanim.h"
#include "scheme.h"
#include "game/gpu_sprite_test.h"
#include "game/gpu_sprite_coverage.h"
#include "display/gpu_path_trace.h"
#include "display/window_presentation.h"
#include "dsurface.h"
#include "_surface.h"
#include "abuffer.h"
#include "zbuffer.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <thread>
#include <vector>

extern HANDLE DAT_00B78168;
#ifdef C1_COUNT
namespace ReplayCost {
unsigned long long initialHits, visited, compared;
}
#endif

namespace {
using namespace YR::Display;
enum Pattern { Miss, Tail, FirstHalf, LastHalf, All, Chain, Gap, OtherSurface };
constexpr const char* names[] = {"miss", "tail", "first", "last", "all", "chain", "gap", "other_surface"};
constexpr int limit = 4096;

// Compare the entire closure against the original backwards search, without
// replaying synthetic depth and warp data. Keep the quadratic oracle test-only.
bool CheckClosure()
{
    DSurface a(64, 8), b(64, 8), c(64, 8);
    Surface* surfaces[] = {&a, &b, &c};
    unsigned seed = 303;
    const auto pick = [&](unsigned bound) {
        seed = seed * 1664525u + 1013904223u;
        return (seed >> 8) % bound;
    };
    unsigned short z{};
    const auto overlaps = [](const auto& first, const auto& second) {
        return Scene_Coverage_Overlaps(first.bounds, first.rows, second.bounds, second.rows);
    };
    batch.rows.resize(1);
    batch.rows[0].firstColumn = 2;
    batch.rows[0].pixelCount = 1;
    for (int trial = 0; trial < 1024; ++trial) {
        batch.pending.clear();
        std::array<bool, 48> expected{};
        ReplayRange hits;
        for (auto& flag : expected) {
            const auto dest = pick(3);
            PendingDraw draw{};
            draw.target.surface = surfaces[dest];
            draw.target.depth = pick(2) ? &z : nullptr;
            if (pick(2)) draw.mirror.surface = surfaces[(dest + 1 + pick(2)) % 3];
            draw.mirror.x = int(pick(61));
            draw.mirror.y = int(pick(7));
            draw.command = {int(pick(61)), int(pick(7)), 4, 1};
            draw.command.mode = pick(3) ? SceneRasterMode::Solid :
                pick(2) ? SceneRasterMode::Terrain : SceneRasterMode::Warp25;
            flag = pick(5) == 0;
            batch.Queue(std::move(draw));
            if (flag) hits.Include(batch.pending.back());
        }
        for (auto i = expected.size(); i-- > 0;) {
            if (!expected[i]) continue;
            const auto& later = batch.pending[i];
            const auto area = Coverage_On(later, later.target.surface);
            for (std::size_t j = 0; j < i; ++j) {
                const auto& earlier = batch.pending[j];
                expected[j] = expected[j] ||
                    (later.target.depth && earlier.target.depth && overlaps(area, Coverage_On(earlier, earlier.target.surface))) ||
                    overlaps(area, Coverage_On(earlier, later.target.surface)) ||
                    (later.mirror.surface && overlaps(Coverage_On(later, later.mirror.surface), Coverage_On(earlier, later.mirror.surface)));
            }
        }
        auto count = Select_Predecessors(hits.count, hits.first, hits.last);
        for (std::size_t i = 0; i < expected.size(); ++i) {
            if (batch.pending[i].selection.selected != expected[i]) return false;
            count -= expected[i];
        }
        if (count) return false;
    }
    batch.pending.clear();
    batch.rows.clear();
    return true;
}

bool RunCase(DSurface& surface, int n, Pattern pattern)
{
    DSurface mirror(8, 2);
    const int half = n / 2;
    const int hits = pattern == Miss ? 0 : pattern == All ? n :
        (pattern == Chain || pattern == Tail) ? 1 : half;
    const int replayed = pattern == Chain ? n : hits;
    const Rect read(pattern == Chain ? n : 0, 0, 1, 1);
#ifdef C1_COUNT
    using namespace ReplayCost;
    initialHits = visited = compared = 0;
    constexpr int start = 0, samples = 1;
#else
    constexpr int start = -5, samples = 101;
    std::array<double, samples> us{};
#endif
    // Rebuild exactly n draws per access, outside timing. A reused, compacted
    // queue would change the number and order of predecessors between samples.
    for (int sample = start; sample < samples; ++sample) {
        batch.pending.clear();
        for (int i = 0; i < n; ++i) {
            const bool hit = pattern == All || (pattern == Tail && i == n - 1) || (pattern == FirstHalf && i < half)
                || ((pattern == LastHalf || pattern == Gap || pattern == OtherSurface) && i >= half);
            PendingDraw draw{};
            // Same coordinates but no shared color or depth. Spatial tests
            // alone cannot reject this prefix of unrelated commands.
            draw.target.surface = pattern == OtherSurface && !hit ? &mirror : &surface;
            if (pattern == Gap && hit) {
                draw.mirror.surface = &mirror;
                draw.mirror.x = 4;
            }
            draw.command = {pattern == Chain ? i : (hit || pattern == OtherSurface) ? 0 : 2,
                0, pattern == Chain ? 2 : 1,
                1, 0, 0, 0, 0, unsigned(i + 1), SceneRasterMode::Solid, 0};
            batch.Queue(std::move(draw));
        }
        const auto begin = std::chrono::steady_clock::now();
        const bool ok = Materialize(&surface, &read, "C1");
        const auto end = std::chrono::steady_clock::now();
        if (!ok || batch.pending.size() != n - replayed) return false;
#ifndef C1_COUNT
        if (sample >= 0) us[sample] = std::chrono::duration<double, std::micro>(end - begin).count();
#endif
    }
    // One post-check per case, suppressing implicit replay of the surviving queue.
    const SpriteLockScope suppress(&surface, &mirror);
    auto* pixels = static_cast<unsigned short*>(surface.Lock());
    if (!pixels) return false;
    const bool correct = (!hits || pixels[read.X] == (pattern == FirstHalf ? half : n))
        && (pattern != Chain || pixels[0] == 1);
    if (!surface.Unlock() || !correct || (pattern == Gap && mirror.Get_Pixel({4, 0}) != n)) return false;
    if (pattern == OtherSurface && (batch.pending.front().target.surface != &mirror ||
        batch.pending.back().command.tint != half)) return false;
#ifdef C1_COUNT
    const auto played = n - batch.pending.size();
    batch.pending.clear();
    std::printf("%s,%d,%llu,%llu,%llu,%llu\n", names[pattern], n, initialHits, visited, compared, played);
    if (initialHits != hits || played != replayed) return false;
    // visited counts unselected predecessors examined on either selection path.
    // compared counts candidate pairs before surface/depth identity tests.
    if (pattern == OtherSurface) return visited <= half && compared == 0;
    const int pairs = pattern == Chain ? n - 1 : 0;
    return compared == pairs
        && visited == (pattern == LastHalf || pattern == Gap ? half : pattern == Tail ? n - 1 : pairs);
#else
    batch.pending.clear();
    // Sort the fixed sample set once per case for nearest-rank quantiles.
    std::sort(us.begin(), us.end());
    std::printf("%s,%d,%.3f,%.3f,%.3f\n", names[pattern], n, us[50], us[95], us[99]);
    return true;
#endif
}
}

#ifndef C1_COUNT
#include "gpu_cost_cases.inc"
#include "transparent_replay_check.inc"
#endif

int main(int argc, char** argv)
{
    SetEnvironmentVariableA("YR_X64_GPU_SPRITES", "1");
    SetEnvironmentVariableA("YR_X64_GPU_TERRAIN", "1");
#ifndef C1_COUNT
    if (argc == 3) return TraceCost(argv[1], argv[2]) ? 0 : 3;
#endif
    SetEnvironmentVariableA("YR_X64_GPU_PATH_TRACE", nullptr);
    SetEnvironmentVariableA("YR_X64_GPU_SPRITE_TRACE", nullptr);
#ifndef C1_COUNT
    if (argc == 2 && std::strcmp(argv[1], "--bench-transparent") == 0)
        return TransparentCost(false) ? 0 : 5;
#endif
    DSurface surface(limit + 2, 2);
    if (!CheckClosure()) return 2;
#ifndef C1_COUNT
    if (argc == 2 && !std::strcmp(argv[1], "--terrain-mirrors")) {
        if (!TerrainCost()) return 4;
        std::puts("PASS 1024 predecessor comparisons and 15215 retained draws across 384 copies.");
        return 0;
    }
#endif
    batch.rows.emplace_back();
    batch.pending.reserve(limit);
#ifdef C1_COUNT
    std::puts("case,n,hits,visited,compared,replayed");
#else
    std::puts("case,n,median_us,p95_us,p99_us");
#endif
    for (int n : {256, 512, 1024, 2048, limit}) {
        for (auto pattern : {Miss, Tail, FirstHalf, LastHalf, All, Chain, Gap, OtherSurface}) {
            if (!RunCase(surface, n, pattern)) {
                std::fprintf(stderr, "C1 failed: %s n=%d\n", names[pattern], n);
                return 1;
            }
        }
    }
#ifndef C1_COUNT
    Clear_Batch();
    if (!OtherCosts()) return 4;
    if (!CheckTransparentReplay() || !TransparentCost(true)) return 5;
#endif
    return 0;
}
