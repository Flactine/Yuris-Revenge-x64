// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "../task_workers.h"
#include <xmmintrin.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <utility>

namespace YR::Display {

inline constexpr unsigned MaxPreparationWorkers = 4;

// Only for independent, deterministic render inputs. A callback may outlive
// the draw that requested it. It never owns a game object, cache entry, device,
// surface or a reference to the caller. No waits in the rendering path.
inline unsigned PreparationWorkers() noexcept
{
    return Workers::RenderLimit();
}

// One owner fills an idle slot, then publishes it once. Workers claim distinct
// jobs. The owner does the largest one and takes any unclaimed work. It can
// always compute a late job privately, even if the OS deschedules a helper.
template<class Task, unsigned Capacity>
class PreparationBatch {
    static_assert(Capacity > 0);
    using Result = typename Task::Result;
    struct Slot {
        Task input{};
        Result output{};
        std::atomic<bool> ready{};
    };
    std::array<Slot, Capacity> slots{};
    PTP_WORK work{};
    std::atomic<bool> busy{};
    std::atomic<unsigned> users{}, next{};
    unsigned count{}, first{}, control{};

    unsigned Index(unsigned i) const noexcept { return i == first ? 0 : i; }

    void Release() noexcept
    {
        if (users.fetch_sub(1, std::memory_order_acq_rel) != 1) return;
        // A late worker, not necessarily the caller, can own the last pin.
        for (unsigned i = 0; i < count; ++i) slots[i].input.Reset();
        count = 0;
        busy.store(false, std::memory_order_release);
    }

    static void CALLBACK Compute(PTP_CALLBACK_INSTANCE, void* context, PTP_WORK) noexcept
    {
        auto& task = *static_cast<PreparationBatch*>(context);
        // Match startup's round-towards-zero and the caller's denormal mode.
        // Always restore the pool thread's original floating-point state.
        Workers::Scope scope(task.control);
        for (;;) {
            const unsigned i = task.next.fetch_add(1, std::memory_order_relaxed);
            if (i >= task.count) break;
            auto& slot = task.slots[task.Index(i)];
            if (std::as_const(slot.input).Compute(slot.output))
                slot.ready.store(true, std::memory_order_release);
        }
        task.Release();
    }

    bool Start(unsigned workers) noexcept
    {
        if (work) return true;
        work = Workers::SharedPool().Create(Compute, this, workers);
        return work != nullptr;
    }

public:
    struct Stats { unsigned workers{}, ready{}, late{}; };
    PreparationBatch() = default;
    PreparationBatch(const PreparationBatch&) = delete;
    PreparationBatch& operator=(const PreparationBatch&) = delete;
    ~PreparationBatch() { Drain(); }

    bool Open() noexcept
    {
        bool idle = false;
        if (!busy.compare_exchange_strong(idle, true, std::memory_order_acquire)) return false;
        users.store(1, std::memory_order_relaxed);
        return true;
    }
    bool Full() const noexcept { return count == Capacity; }
    Task& Append() noexcept
    {
        auto& slot = slots[count++];
        slot.ready.store(false, std::memory_order_relaxed);
        return slot.input;
    }
    void Cancel() noexcept { Release(); }

    // Only the owner invokes consume. Output storage is swappable as soon as
    // ready becomes true. The owner never reads an unfinished output.
    template<class Consume>
    Stats Run(unsigned budget, unsigned largest, Consume&& consume) noexcept
    {
        static_assert(noexcept(consume(0u, std::declval<const Task&>(), static_cast<Result*>(nullptr))));
        Workers::Scope ownerScope(_mm_getcsr());
        Stats stats;
        budget = (std::min)(budget, MaxPreparationWorkers);
        if (count >= 2 && largest < count && budget && Workers::Depth == 1 && Start(budget)) {
            stats.workers = (std::min)(budget, count - 1);
            control = _mm_getcsr();
            first = largest;
            next.store(1, std::memory_order_relaxed);
            users.fetch_add(stats.workers, std::memory_order_relaxed);
            for (unsigned i = 0; i < stats.workers; ++i) SubmitThreadpoolWork(work);
            std::array<bool, Capacity> local{};
            unsigned i = first;
            for (;;) {
                local[i] = true;
                consume(i, std::as_const(slots[i].input), nullptr);
                const auto claimed = next.fetch_add(1, std::memory_order_relaxed);
                if (claimed >= count) break;
                i = Index(claimed);
            }
            for (i = 0; i < count; ++i) {
                if (local[i]) continue;
                auto& slot = slots[i];
                const bool ready = slot.ready.load(std::memory_order_acquire);
                if (ready) ++stats.ready;
                else ++stats.late;
                consume(i, std::as_const(slot.input), ready ? &slot.output : nullptr);
            }
        } else {
            for (unsigned i = 0; i < count; ++i) consume(i, std::as_const(slots[i].input), nullptr);
        }
        Release();
        return stats;
    }

    // Called on the owner only after the last scope, outside all display locks.
    void Drain() noexcept
    {
        if (work) {
            Workers::SharedPool().Close(std::exchange(work, nullptr));
        }
    }
};

} // namespace YR::Display
