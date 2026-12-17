// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "cpu_pair.h"
#include "../display/raster_bins.h"
#include <algorithm>
#include <chrono>
#include <new>
#include <utility>

namespace YR::Display::RasterBins {

// Offline experiment. The caller owns the clipped, immutable command storage
// through both joins. Never wait for this work inside Submit_Locked.
struct Output {
    std::vector<CommandBin> bins;
    std::vector<unsigned> indices;
    RasterWork work{};
};

// History gates continuity only. Dispatch and split depend on this batch.
struct Schedule {
    using Clock = std::chrono::steady_clock;
    static constexpr auto MaxGap = std::chrono::microseconds(100);
    static constexpr unsigned MinCommands = 4096;
    static constexpr unsigned MinIndices = 32768;
    Clock::time_point finished{};
    std::size_t cells{};
    unsigned across{}, commands{};
    bool initialize{};

    bool Continuous(Grid grid, unsigned n, Clock::time_point now) const noexcept
    {
        if (n < MinCommands || commands < MinCommands ||
            grid.size != cells || grid.across != across ||
            now < finished || now - finished >= MaxGap) return false;
        const unsigned high = (std::max)(commands, n);
        return high - (std::min)(commands, n) <= high / 4;
    }

    // Sample only warm, validated ordinary batches. Divide the stream into
    // eight regions, jittering the probe within each stratum so a repeated
    // command pattern doesn't always hit the same position. No RNG state.
    static unsigned Cut(std::span<const SpriteRasterCommand> batch) noexcept
    {
        constexpr unsigned regions = 8, samples = 128, commandCost = 4;
        const std::uint64_t n = batch.size();
        if (!n) return 0;
        unsigned costs[regions]{};
        unsigned indices = 0;
        for (unsigned i = 0; i < samples; ++i) {
            const auto offset = (i * 159 + 128) % 256;
            const auto& c = batch[(i * 256 + offset) * n / (samples * 256)];
            const unsigned cols = unsigned(c.x + c.width - 1) / BinWidth - unsigned(c.x) / BinWidth + 1;
            const unsigned rows = unsigned(c.y + c.height - 1) / GroupHeight - unsigned(c.y) / GroupHeight + 1;
            indices += cols * rows;
            costs[i / (samples / regions)] += cols * rows + commandCost;
        }
        if (indices * n < MinIndices * samples) return 0;

        // Interpolate only within the region containing half the estimated
        // work. With at most 64,800 cells per command the sums fit unsigned.
        unsigned target = (indices + samples * commandCost) / 2;
        unsigned region = 0;
        while (region + 1 < regions && target > costs[region]) {
            target -= costs[region];
            ++region;
        }
        const auto within = n * target / costs[region];
        const auto cut = (region * n + within + regions / 2) / regions;
        return static_cast<unsigned>(std::clamp(cut, n / regions, n - n / regions));
    }
};

struct Cursors {
    Schedule schedule;
    static constexpr std::size_t Limit = (3840 / BinWidth) * (2160 / GroupHeight);
    // Two private tables. A gap keeps even an unaligned boundary from
    // putting both threads' frequently updated cursors on one cache line.
    static constexpr std::size_t Gap = std::hardware_destructive_interference_size / sizeof(unsigned);
    std::unique_ptr<unsigned[]> data;
    std::size_t capacity{};

    Cursors() = default;
    Cursors(Cursors&& other) noexcept { *this = std::move(other); }
    Cursors& operator=(Cursors&& other) noexcept
    {
        if (this != &other) {
            data = std::move(other.data);
            capacity = std::exchange(other.capacity, 0);
            schedule = std::exchange(other.schedule, Schedule{});
        }
        return *this;
    }

    unsigned* Back() noexcept { return data ? data.get() + capacity + Gap : nullptr; }

    bool Prepare(std::size_t size) noexcept
    {
        if (!size || size > Limit) return false;
        if (size > capacity) {
            auto next = std::unique_ptr<unsigned[]>(new (std::nothrow) unsigned[size * 2 + Gap]);
            if (!next) return false;
            data = std::move(next);
            capacity = size;
        }
        return true;
    }
};

// Each half counts into its own contiguous table. Replace counts
// with disjoint cursors in the existing prefix pass. No final fixup walk.
inline bool Prefix(std::span<CommandBin> bins, unsigned* front, unsigned* back,
                   std::size_t& total) noexcept
{
    total = 0;
    for (std::size_t i = 0; i < bins.size(); ++i) {
        const auto middle = total + front[i];
        const auto end = middle + back[i];
        if (end > MaxIndices) return false;
        front[i] = static_cast<unsigned>(total);
        back[i] = static_cast<unsigned>(end);
        bins[i] = {front[i], static_cast<unsigned>(end - total)};
        total = end;
    }
    return true;
}

inline void AppendWork(RasterWork& a, const RasterWork& b) noexcept
{
    a.direct += b.direct;
    a.longRuns += b.longRuns;
    if (!b.bounds.right) return;
    if (!a.bounds.right) a.bounds = b.bounds;
    else {
        a.bounds.left = (std::min)(a.bounds.left, b.bounds.left);
        a.bounds.top = (std::min)(a.bounds.top, b.bounds.top);
        a.bounds.right = (std::max)(a.bounds.right, b.bounds.right);
        a.bounds.bottom = (std::max)(a.bounds.bottom, b.bounds.bottom);
    }
}

enum class Outcome { Serial, Parallel, Unsupported, Overflow, Cancelled };

inline Outcome RunSerial(Grid grid, std::span<const SpriteRasterCommand> commands,
                      bool initialize, Output& out, std::stop_token cancel)
{
    out.work = {};
    if (!Serial(grid, commands, out.bins, out.indices, [&](unsigned, const auto& c) {
        out.work.Include(c, initialize);
        return true;
    })) return Outcome::Overflow;
    return cancel.stop_requested() ? Outcome::Cancelled : Outcome::Serial;
}

// Only complete, ordinary results may be consumed. Both spans stay valid
// through the two joins. No allocation or container growth in either task.
template<class Executor>
inline Outcome Partition(Executor& pair, Grid grid, std::span<const SpriteRasterCommand> commands,
                         bool initialize, Output& out, Cursors& scratch, unsigned cut,
                         std::stop_token cancel = {})
{
    using Result = Cpu::Pair::Result;
    if (cancel.stop_requested()) return Outcome::Cancelled;
    if (!pair.Enabled() || !cut || cut >= commands.size() || !scratch.Prepare(grid.size))
        return RunSerial(grid, commands, initialize, out, cancel);

    auto* front = scratch.data.get();
    auto* back = scratch.Back();
    auto count = [&](auto range, auto increment) noexcept {
        for (const auto& c : range) Visit(c, grid.across, increment);
    };
    auto result = pair.Run([&]() noexcept {
        std::fill_n(front, grid.size, 0u);
        count(commands.first(cut), [&](unsigned k) { ++front[k]; });
    }, [&]() noexcept {
        std::fill_n(back, grid.size, 0u);
        count(commands.subspan(cut), [&](unsigned k) { ++back[k]; });
    }, cancel);
    if (result == Result::Cancelled) return Outcome::Cancelled;

    out.bins.resize(grid.size);
    std::size_t total;
    if (!Prefix(out.bins, front, back, total)) return Outcome::Overflow;
    out.indices.resize(total);
    RasterWork tail{};
    // Fill from opposite ends. Reversing both traversal and cursor for
    // the tail retains ascending command IDs in every bin. RasterWork is
    // only rectangle union and integer sums for ordinary commands.
    auto first = [&]() noexcept {
        RasterWork work{};
        for (unsigned i = 0; i < cut; ++i) {
            const auto& c = commands[i];
            Visit(c, grid.across, [&](unsigned k) { out.indices[front[k]++] = i; });
            work.Include(c, initialize);
        }
        out.work = work;
    };
    auto second = [&]() noexcept {
        RasterWork work{};
        for (auto i = static_cast<unsigned>(commands.size()); i > cut;) {
            const auto& c = commands[--i];
            Visit(c, grid.across, [&](unsigned k) { out.indices[--back[k]] = i; });
            work.Include(c, initialize);
        }
        tail = work;
    };
    // Overlap the longer command range with the worker's wake.
    result = cut < commands.size() - cut ? pair.Run(second, first, cancel) : pair.Run(first, second, cancel);
    if (result == Result::Cancelled) return Outcome::Cancelled;
    AppendWork(out.work, tail);
    return result == Result::Parallel ? Outcome::Parallel : Outcome::Serial;
}

// One schedule per independent stream. Clearing it first also invalidates
// stale history on cancellation, unsupported passes and allocation errors.
template<class Clock = Schedule::Clock, class Executor>
inline Outcome Build(Executor& pair, Grid grid, std::span<const SpriteRasterCommand> commands,
                     bool initialize, bool split, Output& out, Cursors& scratch,
                     std::stop_token cancel = {})
{
    const auto previous = std::exchange(scratch.schedule, Schedule{});
    if (split) return Outcome::Unsupported;
    if (cancel.stop_requested()) return Outcome::Cancelled;
    if (commands.size() > (std::numeric_limits<unsigned>::max)()) return Outcome::Overflow;
    const auto n = static_cast<unsigned>(commands.size());
    const bool eligible = pair.Enabled() && n >= Schedule::MinCommands && grid.size <= Cursors::Limit;
    if (!eligible) return RunSerial(grid, commands, initialize, out, cancel);
    const bool warm = previous.initialize == initialize &&
        previous.Continuous(grid, n, Clock::now());
    const auto cut = warm ? Schedule::Cut(commands) : 0u;
    const auto outcome = Partition(pair, grid, commands, initialize, out, scratch, cut, cancel);
    if (outcome == Outcome::Parallel || (outcome == Outcome::Serial && !cut)) {
        auto& next = scratch.schedule;
        next.initialize = initialize;
        next.cells = grid.size;
        next.across = grid.across;
        next.commands = n;
        next.finished = Clock::now();
    }
    return outcome;
}

} // namespace YR::Display::RasterBins
