// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "../../task_workers.h"
#include <cstdint>
#include <utility>

namespace YR::ECS {
inline bool SimulationConfigured() noexcept { return Workers::SimulationBudget().configured; }
// Diagnostic totals belong to the submitting thread. Never use these to
// select simulation results or feed replay/network checksums.
struct WorkTotals {
    std::uint64_t batches{}, submissions{}, assisted{}, items{}, offloaded{};
    std::uint64_t elapsedTicks{}, joinTicks{};
};
inline thread_local WorkTotals navigationWork, assaultWork, fogWork, shroudWork;
#if defined(YR_ZEP_BENCHMARK)
// Only count actual owner commits, never include scheduling in the digest.
struct ShroudAudit {
    std::uint64_t cells{}, reused{}, changes{}, digest{};
    std::uint64_t revealTicks{}, refreshTicks{}, refreshedCells{};
    bool awaitingRefresh{};
    void Record(unsigned slot, char shadow, char fog, bool used, bool changed) noexcept
    {
        ++cells;
        reused += used;
        if (!changed) return;
        ++changes;
        const auto value = (std::uint64_t(slot) << 16) | (std::uint8_t(shadow) << 8) | std::uint8_t(fog);
        digest = (digest ^ value) * 1099511628211ull;
    }
};
inline thread_local ShroudAudit shroudAudit;
#endif
namespace Detail {
class ParallelBatch {
    PTP_WORK work{};
    std::atomic<bool> busy{};
    std::atomic<std::uint64_t> next{};
    unsigned count{}, grain{}, chunks{}, control{};
    void* context{};
    void (*invoke)(void*, unsigned, unsigned) noexcept {};
    unsigned Compute() noexcept
    {
        unsigned completed = 0;
        for (;;) {
            const auto chunk = next.fetch_add(1, std::memory_order_relaxed);
            if (chunk >= chunks) break;
            const unsigned begin = static_cast<unsigned>(chunk * grain);
            const unsigned length = (std::min)(grain, count - begin);
            invoke(context, begin, begin + length);
            completed += length;
        }
        return completed;
    }
    static void CALLBACK Callback(PTP_CALLBACK_INSTANCE, void* value, PTP_WORK) noexcept
    {
        auto& batch = *static_cast<ParallelBatch*>(value);
        Workers::Scope scope(batch.control);
        batch.Compute();
    }
public:
    template<class F>
    unsigned Run(unsigned size, unsigned step, F& fn, WorkTotals* totals) noexcept
    {
        const unsigned limit = Workers::SimulationLimit();
        if (totals) { ++totals->batches; totals->items += size; }
        bool idle = false;
        if (!limit || Workers::Depth || size <= step ||
            !busy.compare_exchange_strong(idle, true, std::memory_order_acquire)) {
            Workers::Scope scope(_mm_getcsr());
            fn(0, size);
            return 0;
        }
        if (!work) work = Workers::SharedPool().Create(Callback, this);
        if (!work) {
            Workers::Scope scope(_mm_getcsr());
            fn(0, size);
            busy.store(false, std::memory_order_release);
            return 0;
        }
        count = size; grain = step; chunks = 1 + (size - 1) / step;
        control = _mm_getcsr(); context = &fn;
        invoke = [](void* value, unsigned begin, unsigned end) noexcept {
            (*static_cast<F*>(value))(begin, end);
        };
        const unsigned helpers = (std::min)(limit, (size - 1) / step);
        // Reserve the first chunk for the owner so it always participates.
        next.store(1, std::memory_order_relaxed);
        for (unsigned i = 0; i < helpers; ++i) SubmitThreadpoolWork(work);
        unsigned owned = step;
        {
            Workers::Scope scope(control);
            fn(0, step);
            owned += Compute();
        }
        // Only simulation safe points may call this synchronous API. In
        // particular, callers must release display/world locks beforehand.
        // All ranges have been claimed. Cancel unstarted callbacks rather
        // than queueing a no-op behind unrelated rendering work. Ranges
        // currently executing still have to finish before releasing input.
#if defined(YR_ZEP_BENCHMARK)
        LARGE_INTEGER joinStart{};
        if (totals) QueryPerformanceCounter(&joinStart);
#endif
        WaitForThreadpoolWorkCallbacks(work, TRUE);
#if defined(YR_ZEP_BENCHMARK)
        if (totals) {
            LARGE_INTEGER finish;
            QueryPerformanceCounter(&finish);
            totals->joinTicks += finish.QuadPart - joinStart.QuadPart;
        }
#endif
        if (totals) {
            totals->submissions += helpers;
            totals->assisted += owned != size;
            totals->offloaded += size - owned;
        }
        context = nullptr;
        busy.store(false, std::memory_order_release);
        return helpers;
    }
    // Owner-only safe-point operations, no concurrent Run/Drain/Shutdown.
    void Drain() noexcept { if (work) WaitForThreadpoolWorkCallbacks(work, FALSE); }
    void Shutdown() noexcept
    {
        Workers::SharedPool().Close(std::exchange(work, nullptr));
    }
    ~ParallelBatch() { Shutdown(); }
};
inline ParallelBatch& Batch() noexcept { static ParallelBatch batch; return batch; }
} // namespace Detail

// Pure computations over stable, disjoint half-open ranges; no game objects,
// RNG, callbacks into extensions, structural mutation or order-sensitive commit.
// The same callable handles serial and parallel paths. Zero grain means one.
// Returns submitted helper callbacks (some may find the owner finished all
// remaining chunks), never completion order or a simulation-visible result.
template<class F>
unsigned ParallelFor(unsigned count, unsigned grain, F&& fn, WorkTotals* totals = nullptr) noexcept
{
    static_assert(noexcept(fn(0u, 0u)));
    if (!count) return 0;
    auto invoke = [&fn](unsigned begin, unsigned end) noexcept { fn(begin, end); };
#if defined(YR_ZEP_BENCHMARK)
    LARGE_INTEGER start{};
    if (totals) QueryPerformanceCounter(&start);
#endif
    const unsigned submitted = Detail::Batch().Run(count, (std::max)(grain, 1u), invoke, totals);
#if defined(YR_ZEP_BENCHMARK)
    if (totals) {
        LARGE_INTEGER finish;
        QueryPerformanceCounter(&finish);
        totals->elapsedTicks += finish.QuadPart - start.QuadPart;
    }
#endif
    return submitted;
}
inline void DrainParallelWork() noexcept { Detail::Batch().Drain(); }
inline void BindParallelLifetime() noexcept { (void)Detail::Batch(); }
inline void ShutdownParallelWork() noexcept { Detail::Batch().Shutdown(); }
} // namespace YR::ECS
