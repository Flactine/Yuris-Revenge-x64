// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <windows.h>
#include <cstddef>
#include <cstdint>
#include <utility>

namespace YR::Display {

// A single traced sprite submission owns these totals. The scope never
// crosses a frame handoff. A nested submission restores its caller's sample.
class RasterUploadTrace final {
    static inline constinit thread_local RasterUploadTrace* current{};
    RasterUploadTrace* previous;
    HANDLE profile{};
    DWORD lastSwitches{};

public:
    struct Dispatch {
        long long switches{};
        unsigned long long reasons{};

        void Add(DWORD count, DWORD64 mask) noexcept
        {
            switches += count;
            reasons |= mask;
        }
    };
    struct Sample {
        std::size_t bytes{};
        std::int64_t ticks{};
        std::int64_t cycles{};
        Dispatch dispatch{};
    };
    Sample commands, rows, images, tables, bins, high;
    const char* prior = "none";
    const char* selection = "none";
    unsigned slot{};
    std::size_t spareBytes{};
    std::int64_t probeTicks{};

private:
    Dispatch total{-1};

    // Each successful read clears this thread's wait-reason mask. Accumulate
    // every interval in total, including the gaps between upload calls.
    void Snapshot(Dispatch* part = nullptr) noexcept
    {
        if (!profile || total.switches < 0) return;
        PERFORMANCE_DATA data{};
        data.Size = sizeof(data);
        data.Version = PERFORMANCE_DATA_VERSION;
        if (ReadThreadProfilingData(profile, READ_THREAD_PROFILING_FLAG_DISPATCHING, &data) != ERROR_SUCCESS) {
            total = {-1}; // Never report missing counters as an uninterrupted run.
            return;
        }
        const DWORD delta = data.ContextSwitchCount - lastSwitches;
        lastSwitches = data.ContextSwitchCount;
        total.Add(delta, data.WaitReasonBitMap);
        if (part) part->Add(delta, data.WaitReasonBitMap);
    }

public:
    explicit RasterUploadTrace(bool dispatch = false) noexcept : previous(std::exchange(current, this))
    {
        // Never touch a different profiler or another thread. Only the
        // explicitly requested file trace needs dispatch counters.
        if (!dispatch || previous) return;
        const auto thread = GetCurrentThread();
        BOOLEAN enabled{};
        HANDLE handle{};
        if (QueryThreadProfiling(thread, &enabled) != ERROR_SUCCESS || enabled ||
            EnableThreadProfiling(thread, THREAD_PROFILING_FLAG_DISPATCH, 0, &handle) != ERROR_SUCCESS)
            return;
        profile = handle;
        total = {};
        Snapshot();
        if (total.switches >= 0) total = {};
    }

    ~RasterUploadTrace()
    {
        if (profile) DisableThreadProfiling(profile);
        current = previous;
    }
    RasterUploadTrace(const RasterUploadTrace&) = delete;
    RasterUploadTrace& operator=(const RasterUploadTrace&) = delete;

    static RasterUploadTrace* Current() noexcept { return current; }
    Dispatch ReadDispatch() noexcept
    {
        Snapshot();
        return total;
    }

    // Each actual upload reports its changed tail. No timing, scans or GPU
    // synchronization unless the enclosing sprite submit opted into tracing.
    // Thread cycles include kernel work. They are never converted to time.
    template<Sample RasterUploadTrace::* Field, class Send>
    static std::size_t Measure(Send&& send)
    {
        auto* trace = current;
        if (!trace) return send();
        ULONG64 before{}, after{};
        LARGE_INTEGER begin{}, end{};
        const auto thread = GetCurrentThread();
        trace->Snapshot();
        const auto valid = QueryThreadCycleTime(thread, &before);
        QueryPerformanceCounter(&begin);
        const auto sent = send();
        QueryPerformanceCounter(&end);
        auto& part = trace->*Field;
        if (valid && QueryThreadCycleTime(thread, &after) && after >= before && part.cycles >= 0)
            part.cycles += static_cast<std::int64_t>(after - before);
        else
            part.cycles = -1;
        trace->Snapshot(&part.dispatch);
        part.bytes += sent;
        part.ticks += end.QuadPart - begin.QuadPart;
        return sent;
    }
};

} // namespace YR::Display
