// SPDX-License-Identifier: GPL-3.0-or-later
// Only linked into the opt-in production fixture. Compile with
// /DYR_COMMON_SYNC_PERF=1 for time, =2 for ordinary C++ allocation counts.
#include <chrono>
#include <algorithm>
#include <psapi.h>
#include "persiststream.h"

namespace CommonSyncChecks {
static thread_local unsigned long long allocations, requested;
}

#if YR_COMMON_SYNC_PERF == 2
void* operator new(std::size_t bytes) {
    if (auto* memory = std::malloc(bytes ? bytes : 1)) {
        ++CommonSyncChecks::allocations;
        CommonSyncChecks::requested += bytes;
        return memory;
    }
    throw std::bad_alloc();
}
void* operator new[](std::size_t bytes) { return ::operator new(bytes); }
void operator delete(void* ptr) noexcept { std::free(ptr); }
void operator delete[](void* ptr) noexcept { std::free(ptr); }
void operator delete(void* ptr, std::size_t) noexcept { std::free(ptr); }
void operator delete[](void* ptr, std::size_t) noexcept { std::free(ptr); }
#endif

namespace CommonSyncChecks {
// One actor acquires every target, then loses them in registration order.
// Measure construction and maintenance together. The first sample fills pools.
// Keep this separate from the low-fanout listener test and its allocation counts.
static void BenchmarkTargetRemoval(BuildingTypeClass& type, HouseClass& owner) {
    using Clock = std::chrono::steady_clock;
    constexpr int samples = 64, maxTargets = 128;
    auto ns = [](auto d) { return std::chrono::duration_cast<std::chrono::nanoseconds>(d).count(); };
    for (int count : {32, 64, maxTargets}) {
        std::int64_t create = 0, remove = 0;
        bool valid = true;
        for (int sample = -1; sample < samples; ++sample) {
            Site* targets[maxTargets]{};
            if (sample == 0) allocations = requested = 0;
            const auto start = Clock::now();
            auto* actor = new Site(type, owner);
            for (int i = 0; i < count; ++i) {
                targets[i] = new Site(type, owner);
                actor->CurrentTargets.Add(targets[i]);
                actor->CurrentTargetThreatValues.Add(i);
            }
            const auto built = Clock::now();
            valid &= actor->CurrentTargets.Count() == count && actor->CurrentTargetThreatValues.Count() == count;
            for (int i = 0; i < count; ++i) delete targets[i];
            valid &= !actor->CurrentTargets.Count() && !actor->CurrentTargetThreatValues.Count();
            delete actor;
            const auto end = Clock::now();
            if (sample >= 0) {
                create += ns(built - start);
                remove += ns(end - built);
            }
        }
        const auto calls = allocations, bytes = requested;
        Check(valid, "target removal clears every target and its paired threat");
        std::printf("DENSE_PERF mode=%d targets=%d samples=%d create_ns=%lld remove_ns=%lld "
            "total_ns=%lld cpp_new_calls=%lld cpp_requested_bytes=%lld\n",
            YR_COMMON_SYNC_PERF, count, samples, create, remove, create + remove,
            YR_COMMON_SYNC_PERF == 2 ? static_cast<long long>(calls) : -1LL,
            YR_COMMON_SYNC_PERF == 2 ? static_cast<long long>(bytes) : -1LL);
    }
}

// Fixed stress workload, no production instrumentation. Each sample touches
// every fixture object and request to include both registration and teardown.
// Sort only the 128 recorded durations after measurement for exact percentiles.
static void Benchmark(BuildingTypeClass& type, HouseClass& owner) {
    using Clock = std::chrono::steady_clock;
    constexpr int count = 64, samples = 128, passes = 32;
    const int firstId = Scen->UniqueID, firstFrame = Frame;
    const auto rng = Scen->RandomNumber;
    for (unsigned listeners : {0u, 1u, 8u}) {
        Scen->UniqueID = firstId;
        Scen->RandomNumber = rng;
        Frame = firstFrame;
        std::array<std::int64_t, samples> durations{};
        std::int64_t create = 0, recover = 0, query = 0, remove = 0;
        unsigned longFrames = 0, hits = 0;
        notices = 0;
        bool valid = true;
        allocations = requested = 0;
        for (unsigned i = 0; i < listeners; ++i) valid &= ObserveObjects(i, Display);
        for (int sample = -1; sample < samples; ++sample) {
            ++Frame;
            Site* sites[count];
            void* slots[count];
            TechnoRef refs[count];
            const auto start = Clock::now();
            for (int i = 0; i < count; ++i) sites[i] = new Site(type, owner);
            const auto built = Clock::now();
            {
                // Exercise the native load fixups, then rebuild runtime refs
                // exactly once. No file I/O or scenario transition in this sample.
                SwizzleLoadScope scope;
                for (int i = 0; i < count; ++i) {
                    const SwizzleID saved = 0x100000000ULL + i;
                    slots[i] = reinterpret_cast<void*>(saved);
                    valid &= SUCCEEDED(Swizzler.Here_I_Am(saved, sites[i]));
                    valid &= SUCCEEDED(Swizzler.Swizzle(&slots[i]));
                }
                valid &= SUCCEEDED(Swizzler.Reset());
                for (int i = 0; i < count; ++i) {
                    if (slots[i] != sites[i]) valid = false;
                    else refs[i] = Reference(*static_cast<Site*>(slots[i]));
                }
            }
            const auto restored = Clock::now();
            for (int pass = 0; pass < passes; ++pass)
                for (int i = 0; i < count; ++i) hits += Resolve(refs[i]).object == sites[i];
            const auto queried = Clock::now();
            for (int i = 0; i < count; ++i) delete sites[i];
            valid &= !Resolve(refs[0]).object;
            const auto end = Clock::now();
            if (sample < 0) {
                // Exclude first-use tracker and swizzler growth in every group.
                hits = notices = 0;
                allocations = requested = 0;
                continue;
            }
            auto ns = [](auto delta) { return std::chrono::duration_cast<std::chrono::nanoseconds>(delta).count(); };
            create += ns(built - start);
            recover += ns(restored - built);
            query += ns(queried - restored);
            remove += ns(end - queried);
            auto& duration = durations[sample];
            duration = ns(end - start);
            longFrames += duration > 16666667;
        }
        for (unsigned i = 0; i < listeners; ++i) valid &= StopObservingObjects(i, Display);
        const auto calls = allocations, bytes = requested;
        PROCESS_MEMORY_COUNTERS memory{};
        valid &= !!GetProcessMemoryInfo(GetCurrentProcess(), &memory, sizeof(memory));
        std::sort(durations.begin(), durations.end());
        Check(valid && hits == samples * passes * count && notices == 2 * samples * count * listeners,
            "sync benchmark restores every reference, removes every site and checks all notifications");
        std::printf("SYNC_PERF mode=%d listeners=%u samples=%d sites=%d hits=%u notices=%u "
            "create_ns=%lld restore_ns=%lld resolve_ns=%lld remove_ns=%lld total_ns=%lld "
            "p95_ns=%lld p99_ns=%lld max_ns=%lld over_16ms67=%u process_peak_ws=%zu "
            "cpp_new_calls=%lld cpp_requested_bytes=%lld\n", YR_COMMON_SYNC_PERF, listeners,
            samples, count, hits, notices, create, recover, query, remove, create + recover + query + remove,
            durations[121], durations[126], durations.back(), longFrames, memory.PeakWorkingSetSize,
            YR_COMMON_SYNC_PERF == 2 ? static_cast<long long>(calls) : -1LL,
            YR_COMMON_SYNC_PERF == 2 ? static_cast<long long>(bytes) : -1LL);
    }
    BenchmarkTargetRemoval(type, owner);
    Frame = firstFrame;
    Scen->RandomNumber = rng;
}
}
