// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "render_preparation.h"

namespace YR::Display {
// One detached, speculative value job. Neither polling nor cancellation waits.
// The owner may discard while Compute runs; the Worker pin prevents reuse of
// its immutable input and exclusive output until the callback has returned.
template<class Task> class ForwardPreparation final {
    using Result = typename Task::Result;
    static constexpr unsigned Owner = 1, Worker = 2, Closing = 4, Reading = 8;
    std::atomic<unsigned> users{};
    std::atomic<bool> cancel{};
    Task input{};
    Result output{};
    PTP_WORK work{};
    unsigned control{};
    bool complete{};

    void Release(unsigned pin) noexcept
    {
        unsigned state=users.load(std::memory_order_acquire);
        for (;;) {
            if (!(state & pin)) return;
            const unsigned remaining=state & ~pin;
            if (users.compare_exchange_weak(state,remaining ? remaining : Closing,
                    std::memory_order_acq_rel,std::memory_order_acquire)) {
                if (!remaining) {
                    input.Reset();
                    users.store(0,std::memory_order_release);
                }
                return;
            }
        }
    }

    static void CALLBACK Compute(PTP_CALLBACK_INSTANCE, void* context, PTP_WORK) noexcept
    {
        auto& packet = *static_cast<ForwardPreparation*>(context);
        const auto pins = packet.users.load(std::memory_order_acquire);
        Workers::Scope scope(packet.control);
        packet.complete = !packet.cancel.load(std::memory_order_relaxed) &&
            (pins & Owner) &&
            std::as_const(packet.input).Compute(packet.output);
        packet.Release(Worker);
    }
public:
    ForwardPreparation() = default;
    ForwardPreparation(const ForwardPreparation&) = delete;
    ForwardPreparation& operator=(const ForwardPreparation&) = delete;
    ~ForwardPreparation() { Drain(); }

    bool Active() const noexcept { return (users.load(std::memory_order_acquire) & Owner) != 0; }
    template<class Fill> bool Submit(unsigned budget, Fill&& fill) noexcept
    {
        static_assert(noexcept(fill(std::declval<Task&>())));
        if (!budget || Workers::Depth) return false;
        unsigned idle = 0;
        if (!users.compare_exchange_strong(idle, Owner, std::memory_order_acquire)) return false;
        if (!work) work = Workers::SharedPool().Create(Compute, this, (std::min)(budget, MaxPreparationWorkers));
        if (!work) { users.store(0, std::memory_order_release); return false; }
        input.Reset();
        fill(input);
        complete = false;
        control = _mm_getcsr();
        cancel.store(false, std::memory_order_relaxed);
        users.store(Owner | Worker, std::memory_order_release);
        SubmitThreadpoolWork(work);
        return true;
    }

    // The callback runs exclusively on the owner. A failed computation is
    // reported with nullptr; it never changes the required current-frame draw.
    template<class Consume> bool TryConsume(Consume&& consume) noexcept
    {
        static_assert(noexcept(consume(std::declval<const Task&>(), static_cast<Result*>(nullptr))));
        unsigned ready = Owner;
        if (!users.compare_exchange_strong(ready, Reading, std::memory_order_acquire)) return false;
        consume(std::as_const(input), complete ? &output : nullptr);
        Release(Reading);
        return true;
    }
    void Discard() noexcept
    {
        cancel.store(true, std::memory_order_relaxed);
        Release(Owner);
    }

    // Shutdown only, after detaching the display. Never call on a draw, scene
    // clear, load failure or device reset: those use nonblocking Discard().
    void Drain() noexcept
    {
        Discard();
        if (work) Workers::SharedPool().Close(std::exchange(work, nullptr));
        input.Reset();
        output = Result{};
        users.store(0, std::memory_order_release);
    }
};
}
