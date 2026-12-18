// SPDX-License-Identifier: GPL-3.0-or-later
// Derived from src/house.cpp. EA Section 7 terms apply (COPYING.md).
// CPU-16 standalone experiment. Run yr_ai_placement_check without arguments
// for regression, or use --bench / --spaced for continuous / idle timings.
// Optional second argument: text rows of centerX centerY count (x y)* in
// original candidate order. Coverage is synthetic in both input modes.
#define NOMINMAX
#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <climits>
#include <cstdio>
#include <cstdlib>
#include <float.h>
#include <string_view>
#include <vector>
#include "cpu_pair.h"
#include "always.h"
#include "ai_placement.h"
#include "face.h"
#include "vector.h"

namespace {
using YR::AI::PlacementRanking;
using YR::Cpu::Pair;
using Clock = std::chrono::steady_clock;
constexpr int Limit = PlacementRanking::Limit;
using Order = std::array<Cell, Limit + 1>;
#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "CPU-16 line %d: %s\n", __LINE__, #x); std::exit(1); } } while (false)

void SetRounding()
{
    unsigned word;
    CHECK(!_controlfp_s(&word, _RC_CHOP, _MCW_RC) && (word & _MCW_RC) == _RC_CHOP);
}

struct Request {
    Cell center{32, 32};
    int count;
    Order cells{};

    explicit Request(int n, int seed = 0) : count(n)
    {
        for (int i = 0; i < n; ++i) {
            const int pos = (i * 997 + 2080 + seed * 37) % 4096;
            cells[i] = Cell(pos % 64, pos / 64);
        }
    }
};

// Test-only stand-in for the live coverage array. Only Capture reads it.
int area[512 * 512];
struct Input { Cell cell; int coverage; };
struct Rule {
    Cell center;
    bool defense;
    int facing;

    Input Capture(Cell c) const { return {c, defense ? area[c.X + 512 * c.Y] : 0}; }
    int Score(Input v, int i) const noexcept
    {
        const int x = v.cell.X - center.X, y = v.cell.Y - center.Y;
        if (!defense) return i + 1000 * (std::max)(abs(x), abs(y));
        int offset = 0;
        if (facing != FACING_NONE) {
            const DirType dir(fastmath::atan2(double(-y), double(x)));
            offset = abs(DIR_STEP_8 * facing - dir.As_Dir256());
            if (offset >= DIR_STEP_2) offset = DIR_MAX - offset;
        }
        return i + 1000 * (offset + v.coverage * 128);
    }
};

// Include the old secondary vector and its growth. Materialize the entire
// order once per mode so every cell can be compared outside the timer.
void Original(const Request& source, Rule rule, Order& out)
{
    IndexClass<int, Cell> index;
    DynamicVectorClass<Cell> sorted;
    for (int i = 0; i < source.count; ++i) {
        Cell c = source.cells[i];
        index.Add_Index(rule.Score(rule.Capture(c), i), c);
    }
    for (int i = 0; i < index.Count(); ++i) sorted.Add(index.Fetch_By_Position(i));
    for (int i = 0; i < sorted.Count(); ++i) out[i] = sorted[i];
}

void Serial(const Request& source, Rule rule, Order& out)
{
    PlacementRanking rank(source.count);
    for (int i = 0; i < source.count; ++i) {
        Cell c = source.cells[i];
        rank.Add_Index(rule.Score(rule.Capture(c), i), c);
    }
    rank.Sort();
    for (int i = 0; i < rank.Count(); ++i) out[i] = rank[i];
}

// Only the standalone check can dispatch. One immutable capture pass is
// necessary to release all caller references. Disjoint halves score and
// sort with absolute ordinals, then a single merge emits the caller order.
struct Trial {
    Input frozen[Limit];
    alignas(64) PlacementRanking::Entry rows[Limit];

    bool Run(Pair& pair, const Request& source, Rule rule, Order& out, bool force)
    {
        const int n = source.count;
        if (!pair.Enabled() || n < (force ? 2 : 512) || n > Limit) return false;
        for (int i = 0; i < n; ++i) {
            frozen[i] = rule.Capture(source.cells[i]);
            // Bound the signed result including the largest facing offset
            // so every key retains its unique ordinal before sorting.
            constexpr int maxCoverage = ((INT_MAX - (Limit - 1)) / 1000 - DIR_STEP_2) / 128;
            if (unsigned(frozen[i].coverage) > unsigned(maxCoverage)) return false;
        }
        const Input* input = frozen;
        auto run = [rule, input, dest = rows](int start, int end) noexcept {
            for (int i = start; i < end; ++i) {
                dest[i].ID = rule.Score(input[i], i);
                dest[i].Data = input[i].cell;
            }
            std::sort(dest + start, dest + end);
        };
        const int mid = n / 2;
        CHECK(pair.Run([=]() noexcept { run(0, mid); }, [=]() noexcept { run(mid, n); }) == Pair::Result::Parallel);
        int left = 0, right = mid;
        for (int i = 0; i < n; ++i) {
            const bool first = right == n || (left < mid && rows[left].ID < rows[right].ID);
            out[i] = rows[first ? left++ : right++].Data;
        }
        return true;
    }
};

void CheckCases(Pair& pair)
{
    Trial trial;
    Order baseline, serial, split;
    for (int n : {0, 1, 2, 7, 142, 209, 288, 511, 512, 513, Limit, Limit + 1}) {
        Request source(n);
        if (n > Limit) {
            source.cells[0] = Cell(33, 32);
            source.cells[1000] = source.center; // exact distance-key tie
        }
        for (int f = -2; f < 8; ++f) {
            const Rule rule{source.center, f != -2, f < 0 ? FACING_NONE : f};
            Original(source, rule, baseline);
            Serial(source, rule, serial);
            CHECK(std::equal(baseline.begin(), baseline.begin() + n, serial.begin()));
            for (bool force : {false, true}) {
                const bool ran = trial.Run(pair, source, rule, split, force);
                CHECK(ran == (pair.Enabled() && n >= (force ? 2 : 512) && n <= Limit));
                if (!ran) continue;
                CHECK(std::equal(baseline.begin(), baseline.begin() + n, split.begin()));
                for (int i = 0; i < n; ++i) {
                    const auto& row = trial.rows[i];
                    const int ordinal = row.ID % Limit;
                    CHECK(ordinal >= 0 && ordinal < n && source.cells[ordinal] == row.Data);
                    CHECK(row.ID == rule.Score(rule.Capture(row.Data), ordinal));
                }
            }
            ++area[32 * 512 + 32];
        }
    }

    Request changed(512);
    const Rule defense{changed.center, true, FACING_N};
    const int previous = area[32 * 512 + 32];
    area[32 * 512 + 32] = -1;
    CHECK(!trial.Run(pair, changed, defense, split, false));
    area[32 * 512 + 32] = 20000;
    CHECK(!trial.Run(pair, changed, defense, split, false));
    area[32 * 512 + 32] = previous;
    CHECK(trial.Run(pair, changed, defense, split, false) == pair.Enabled());

    // Exact ties, negative scores, and a violation at the last ordinal.
    for (int key : {0, -1, 1001}) {
        PlacementRanking rank(64);
        IndexClass<int, Cell> original;
        for (int i = 0; i < 64; ++i) {
            const int score = i == 63 ? key : i + 1000 * (i % 5);
            rank.Add_Index(score, Cell(i, 1));
            original.Add_Index(score, Cell(i, 1));
        }
        rank.Sort();
        for (int i = 0; i < 64; ++i) CHECK(rank[i] == original.Fetch_By_Position(i));
    }
}

unsigned long long CpuTicks()
{
    FILETIME start, end, kernel, user;
    CHECK(GetProcessTimes(GetCurrentProcess(), &start, &end, &kernel, &user));
    return std::bit_cast<unsigned long long>(kernel) + std::bit_cast<unsigned long long>(user);
}

void Measure(Pair& pair, const std::vector<Request>& sources, bool defense, bool spaced)
{
    Trial trial;
    Order output[3];
    const char* names[] = {"original", "serial", "forced_pair"};
    const int count = int(sources.size());
    const int calls = count * (spaced ? 3 : 256);
    std::vector<long long> times(calls);
    auto run = [&](int mode, const Request& source) {
        Rule rule{source.center, defense, FACING_W};
        if (mode == 0) Original(source, rule, output[0]);
        else if (mode == 1) Serial(source, rule, output[1]);
        else CHECK(trial.Run(pair, source, rule, output[2], true));
    };
    for (const auto& source : sources) {
        for (int mode = 0; mode < 3; ++mode) run(mode, source);
        for (int mode : {1, 2})
            CHECK(std::equal(output[0].begin(), output[0].begin() + source.count, output[mode].begin()));
    }
    // All six permutations. Idle time precedes each decision, outside its
    // wall timer. Process CPU includes both threads and the timer overhead.
    for (int round = 0; round < 6; ++round) {
        for (int j = 0; j < 3; ++j) {
            const int mode = (round + (round < 3 ? j : 2 * j)) % 3;
            const auto cpu = CpuTicks();
            for (int i = 0; i < calls; ++i) {
                const auto& source = sources[i % count];
                if (spaced) Sleep(1);
                const auto start = Clock::now();
                run(mode, source);
                times[i] = std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - start).count();
            }
            const auto ticks = CpuTicks() - cpu;
            std::sort(times.begin(), times.end());
            std::printf("%s,%d,%d,%s,%d,%d,%lld,%lld,%lld,%llu\n", defense ? "defense" : "distance",
                count, sources[0].count, names[mode], round, calls, times[calls / 2],
                times[calls * 95 / 100], times[calls * 99 / 100], ticks);
        }
    }
}

std::vector<Request> Read(const char* path)
{
    FILE* f = nullptr;
    CHECK(!fopen_s(&f, path, "r"));
    std::vector<Request> result;
    auto cell = [](int x, int y) {
        CHECK(unsigned(x) < 512 && unsigned(y) < 512);
        return Cell(x, y);
    };
    int x, y, n, fields;
    while ((fields = fscanf_s(f, "%d%d%d", &x, &y, &n)) == 3) {
        CHECK(n >= 2 && n <= Limit && result.size() < 1024);
        auto& source = result.emplace_back(0);
        source.count = n;
        source.center = cell(x, y);
        for (int i = 0; i < n; ++i) {
            CHECK(fscanf_s(f, "%d%d", &x, &y) == 2);
            source.cells[i] = cell(x, y);
        }
    }
    CHECK(fields == EOF && !ferror(f) && !result.empty());
    fclose(f);
    return result;
}

std::vector<Request> Synthetic(int stress = 0)
{
    // InnerCells counts from five Wheel of Torture seven-AI snapshots,
    // in slot and house order. Coordinates here are generated, not saved.
    static constexpr int counts[] = {
        240, 268, 266, 254, 236, 204, 226,
        226, 284, 288, 254, 236, 202, 226,
        156, 196, 182, 209, 202, 168, 142,
        180, 224, 212, 222, 222, 220, 172,
        232, 260, 250, 258, 236, 214, 192,
    };
    std::vector<Request> result;
    result.reserve(std::size(counts));
    int seed = 0;
    for (int count : counts) result.emplace_back(stress ? stress : count, seed++);
    return result;
}
} // namespace

int main(int argc, char** argv)
{
    SetRounding();
    Pair disabled(false), pair;
    pair.Run([]() noexcept {}, []() noexcept { SetRounding(); });
    for (int i = 0; i < 512 * 512; ++i) area[i] = (i * 13) % 19;
    CheckCases(disabled);
    CheckCases(pair);
    if (argc == 1) {
        std::printf("CPU-16 scores and order passed, worker=%d, serial/parallel bytes=%zu/%zu\n",
            pair.Enabled(), sizeof(PlacementRanking), sizeof(Trial));
        return 0;
    }
    const bool spaced = std::string_view(argv[1]) == "--spaced";
    CHECK(pair.Enabled() && (spaced || std::string_view(argv[1]) == "--bench") && argc <= 3);
    const auto sources = argc == 3 ? Read(argv[2]) : Synthetic();
    std::puts("rule,bases,first_size,mode,round,calls,p50_ns,p95_ns,p99_ns,process_cpu_100ns");
    for (bool defense : {false, true}) {
        Measure(pair, sources, defense, spaced);
        Measure(pair, Synthetic(Limit), defense, spaced);
    }
}
