// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <atomic>
#include <memory>
#include <stop_token>
#include <system_error>
#include <thread>
#include <type_traits>
#include "cpu_policy.h"

namespace YR::Cpu {

// Single owner, one synchronous batch. No pending queue, futures or detached
// tasks. Callbacks own disjoint outputs and cannot wait on each other.
class Pair {
    enum class State { Idle, Ready, Quit };
    std::atomic<State> state{State::Idle};
    void (*invoke)(void*) noexcept = nullptr;
    void* context = nullptr;
    const std::thread::id owner = std::this_thread::get_id();
    bool running = false; // accessed only by owner
    std::thread worker;

    void Loop() noexcept
    {
        ULONG bytes = 32 * 1024;
        SetThreadStackGuarantee(&bytes);
        for (;;) {
            state.wait(State::Idle, std::memory_order_acquire);
            if (state.load(std::memory_order_relaxed) == State::Quit) return;
            invoke(context);
            state.store(State::Idle, std::memory_order_release);
            state.notify_one();
        }
    }

public:
    enum class Result { Serial, Parallel, Cancelled };

    static bool Available() noexcept
    {
        return MultipleProcessors();
    }

    explicit Pair(bool enable = true) noexcept
    {
        if (!enable || !Available()) return;
        try {
            worker = std::thread([this] { Loop(); });
        } catch (const std::system_error&) {
            // Thread budget exhausted. Both halves can run on the caller.
        } catch (const std::bad_alloc&) {
        }
    }

    Pair(const Pair&) = delete;
    Pair& operator=(const Pair&) = delete;

    ~Pair()
    {
        if (!worker.joinable()) return;
        state.store(State::Quit, std::memory_order_release);
        state.notify_one();
        worker.join();
    }

    bool Enabled() const noexcept { return worker.joinable(); }

    // A stop request suppresses publication, never ownership recovery.
    // Nested calls from either half run inline and cannot replace the slot.
    template<class A, class B>
    Result Run(A&& first, B&& second, std::stop_token cancel = {}) noexcept
    {
        static_assert(std::is_nothrow_invocable_v<A&> && std::is_nothrow_invocable_v<B&>);
        if (cancel.stop_requested()) return Result::Cancelled;
        if (std::this_thread::get_id() != owner || running || !Enabled()) {
            first();
            if (!cancel.stop_requested()) second();
            return cancel.stop_requested() ? Result::Cancelled : Result::Serial;
        }

        running = true;
        auto job = [&]() noexcept { if (!cancel.stop_requested()) second(); };
        context = &job;
        invoke = [](void* p) noexcept { (*static_cast<decltype(job)*>(p))(); };
        state.store(State::Ready, std::memory_order_release);
        state.notify_one();
        first();
        state.wait(State::Ready, std::memory_order_acquire);
        context = nullptr;
        running = false;
        return cancel.stop_requested() ? Result::Cancelled : Result::Parallel;
    }
};

} // namespace YR::Cpu
