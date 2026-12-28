// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <windows.h>
#include <xmmintrin.h>
#include <algorithm>
#include <atomic>
#include <bit>
#include <type_traits>

namespace YR::Workers {
inline constexpr unsigned Maximum = 4;
inline thread_local unsigned Depth = 0;
struct Scope {
    unsigned saved = _mm_getcsr();
    explicit Scope(unsigned control) noexcept { ++Depth; _mm_setcsr(control); }
    Scope(const Scope&) = delete;
    Scope& operator=(const Scope&) = delete;
    ~Scope() noexcept { _mm_setcsr(saved); --Depth; }
};
inline unsigned AllowedHelpers() noexcept
{
    DWORD_PTR allowed{}, system{};
    if (!GetProcessAffinityMask(GetCurrentProcess(), &allowed, &system)) return 0;
    const unsigned cpus = std::popcount(allowed);
    if (cpus < 2) return 0;
    return (std::min)(cpus - 1, Maximum);
}
struct Budget {
    unsigned helpers{};
    bool configured{};
};
inline Budget ReadBudget(const wchar_t* name) noexcept
{
    wchar_t option[2]{};
    const auto n = GetEnvironmentVariableW(name, option, 2);
    if (n != 1 || option[0] < L'0' || option[0] > L'4') return {};
    const unsigned requested = unsigned(option[0] - L'0');
    return {requested ? (std::min)(AllowedHelpers(), requested) : 0u, true};
}
// Absent uses the native baseline. An explicit zero selects the new serial
// path even on a single-core host, so verification never needs a second EXE.
inline const Budget& SimulationBudget() noexcept
{
    static const Budget budget = ReadBudget(L"YR_X64_ECS_WORKERS");
    return budget;
}
inline unsigned SimulationLimit() noexcept { return SimulationBudget().helpers; }
inline unsigned RenderLimit() noexcept
{
    static const unsigned limit = ReadBudget(L"YR_X64_RENDER_WORKERS").helpers;
    return limit;
}

// One bounded OS pool serves both systems. Creation/registration takes a short
// lock; callbacks and callback waits never hold it. No affinity/power changes.
class Pool {
    SRWLOCK lock = SRWLOCK_INIT;
    PTP_POOL pool{};
    unsigned registrations{}, ceiling{};
    bool stopped{}, failed{};
public:
    // Explicit legacy render experiments may request a bounded helper even
    // with both newer environment controls off (e.g. YR_X64_GPU_PREPARE=1).
    PTP_WORK Create(PTP_WORK_CALLBACK callback, void* context, unsigned requested = 0) noexcept
    {
        AcquireSRWLockExclusive(&lock);
        PTP_WORK work{};
        if (!stopped && !failed) {
            const unsigned limit = (std::max)((std::max)(SimulationLimit(), RenderLimit()),
                requested ? (std::min)(AllowedHelpers(), requested) : 0u);
            if (limit && !pool) {
                pool = CreateThreadpool(nullptr);
                if (pool) { SetThreadpoolThreadMaximum(pool, limit); ceiling = limit; }
                else failed = true;
            }
            if (pool) {
                if (limit > ceiling) { SetThreadpoolThreadMaximum(pool, limit); ceiling = limit; }
                TP_CALLBACK_ENVIRON env;
                InitializeThreadpoolEnvironment(&env);
                SetThreadpoolCallbackPool(&env, pool);
                work = CreateThreadpoolWork(callback, context, &env);
                DestroyThreadpoolEnvironment(&env);
                if (work) ++registrations;
                else failed = true;
            }
        }
        ReleaseSRWLockExclusive(&lock);
        return work;
    }
    void Close(PTP_WORK work) noexcept
    {
        if (!work) return;
        WaitForThreadpoolWorkCallbacks(work, FALSE);
        CloseThreadpoolWork(work);
        AcquireSRWLockExclusive(&lock);
        --registrations;
        ReleaseSRWLockExclusive(&lock);
    }
    // At final shutdown, after every owner closed its work. A failed attempt
    // leaves the pool usable; never invalidate another owner's work handle.
    bool Shutdown() noexcept
    {
        AcquireSRWLockExclusive(&lock);
        const bool idle = registrations == 0;
        PTP_POOL closing{};
        if (idle) {
            stopped = true;
            closing = pool;
            pool = nullptr;
        }
        ReleaseSRWLockExclusive(&lock);
        if (closing) CloseThreadpool(closing);
        return idle;
    }
};
// Pool is trivially destructible: work owners may close during static teardown.
static_assert(std::is_trivially_destructible_v<Pool>);
inline Pool& SharedPool() noexcept { static Pool pool; return pool; }
inline bool ShutdownWorkers() noexcept { return SharedPool().Shutdown(); }
} // namespace YR::Workers
