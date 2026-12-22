// SPDX-License-Identifier: GPL-3.0-or-later
// Diagnostic only. Frozen geometry for an offline batch of river orders.
// The worker never receives a game object. No worker output drives movement.
#pragma once
#include "bank_tiles.h"
#include "cpu_pair.h"
#include <chrono>
#include <cstdio>
#include <thread>
#include <vector>

namespace PathBench {
using Clock = std::chrono::steady_clock;
using YR::BankPath::Route;
using YR::BankPath::Work;
struct Profile { int speed, height; };
struct Job { int id, x, y, dx, dy; };
namespace Tiles=YR::BankPath::Tiles;
struct Field {
    Tiles::Lease view;
    int height{};
    std::array<int,256> costs{};
    int Cost(int value) const {
        return (value>>8)==height ? costs[value&255] : 0;
    }
    Route Solve(Work& work,const Job& job) const {
        return work.Find(job.dx,job.dy,[&](int dx,int dy) {
            return Cost(view->Get(job.x+dx,job.y+dy));
        });
    }
};

// Capacity is fixed by the fixture. The producer may reuse the batch
// only after Drain. Release/acquire publishes contiguous completed slots.
struct Batch {
    static constexpr int Capacity=15;
    Field map;
    Profile profile{};
    Tiles::Cache& cache=Tiles::world;
    Tiles::Window windows[Capacity]{};
    int coldReads{}, stale{}, firstRefresh{};
    template<class Read>
    bool Freeze(Read read) {
        if (count!=Capacity) return false;
        for (int i=0;i<count;++i) {
            const auto& j=jobs[i];
            windows[i]=Tiles::Bounds(j.x,j.y,j.dx,j.dy);
        }
        map.view=cache.Acquire(windows,[&](int x,int y){ ++coldReads; return read(x,y); });
        return bool(map.view);
    }
    Job jobs[Capacity]{};
    Route live[Capacity]{}, replies[Capacity]{};
    int count{}, checked{}, hits{}, errors{};
    std::atomic<int> ready{}, state{}; // 0 asleep, 1 run, 2 stop
    Work foreground, background;
    std::thread worker;
    Clock::time_point sent{};
    long long lead[Capacity]{};

    void Start() {
        if (!YR::Cpu::MultipleProcessors()) return;
        worker=std::thread([this] {
            for (;;) {
                state.wait(0);
                if (state.load()==2) return;
                for (int i=0;i<count;++i) {
                    replies[i]=map.Solve(background,jobs[i]);
                    ready.store(i+1,std::memory_order_release);
                }
                state.store(0);
                state.notify_one();
            }
        });
    }
    void Send() {
        ready.store(0);
        sent=Clock::now();
        state.store(1);
        state.notify_one();
    }
    void Drain() {
        if (worker.joinable()) state.wait(1);
    }
    ~Batch() {
        Drain();
        if (worker.joinable()) {
            state.store(2);
            state.notify_one();
            worker.join();
        }
    }
    void Consume(int id) {
        // The trace is valid only if consumption matches the issued cohort.
        if (checked>=count || jobs[checked].id!=id) { ++errors; return; }
        const int i=checked;
        lead[i]=std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-sent).count();
        if (!cache.Current(map.view,windows[i])) ++stale;
        else if (i<ready.load(std::memory_order_acquire)) ++hits;
    }
    void Check(int id,const Route& result) {
        if (checked<count && jobs[checked].id==id) live[checked++]=result;
    }
    // Diagnostic only. Pin this worker, never the game process. There
    // is no guarantee the unpinned owner remains on the sampled core.
    DWORD_PTR PinOtherCore() {
        DWORD_PTR allowed{},system{};
        DWORD bytes=0;
        const DWORD cpu=GetCurrentProcessorNumber();
        if (cpu>=sizeof(DWORD_PTR)*8 || !GetProcessAffinityMask(GetCurrentProcess(),&allowed,&system)) return 0;
        GetLogicalProcessorInformation(nullptr,&bytes);
        if (!bytes || bytes%sizeof(SYSTEM_LOGICAL_PROCESSOR_INFORMATION)) return 0;
        std::vector<SYSTEM_LOGICAL_PROCESSOR_INFORMATION> entries(bytes/sizeof(SYSTEM_LOGICAL_PROCESSOR_INFORMATION));
        if (!GetLogicalProcessorInformation(entries.data(),&bytes)) return 0;
        for (const auto& entry:entries) {
            const DWORD_PTR mask=entry.ProcessorMask & allowed;
            if (entry.Relationship!=RelationProcessorCore || !mask || (mask&(DWORD_PTR(1)<<cpu))) continue;
            return SetThreadAffinityMask(worker.native_handle(),mask&(~mask+1));
        }
        return 0;
    }
    void Report(FILE* log) {
        Drain();
        if (!worker.joinable()) return;
        for (int i=0;i<checked;++i) {
            if (replies[i]!=live[i]) ++errors;
            std::fprintf(log,"probe,%d,%lld,%d\n",jobs[i].id,lead[i],live[i].expanded);
        }
        std::fprintf(log,"shadow,%d,%d,%d\n",checked,hits,errors);
        if (checked!=count || errors || !count) return;
        // Interleave identical jobs after the last gameplay observation.
        // Compare synchronous split, pipelined consumption with exact
        // serial fallback, and serial. Include drain before reusing slots.
        YR::Cpu::Pair pair;
        Route answers[Capacity]{};
        constexpr int rounds=21;
        long long times[3][rounds]{};
        int late=0;
        for (int pass=0;pass<=rounds;++pass) for (int pos=0;pos<3;++pos) {
            const int mode=(pass+pos)%3;
            const auto start=Clock::now();
            if (mode==1) {
                pair.Run([&]() noexcept {
                    for (int i=0;i<count/2;++i) answers[i]=map.Solve(foreground,jobs[i]);
                },[&]() noexcept {
                    for (int i=count/2;i<count;++i) answers[i]=map.Solve(background,jobs[i]);
                });
            } else {
                if (mode==2) Send();
                for (int i=0;i<count;++i) {
                    if (mode==2 && i<ready.load(std::memory_order_acquire)) answers[i]=replies[i];
                    else {
                        if (pass && mode==2) ++late;
                        answers[i]=map.Solve(foreground,jobs[i]);
                    }
                }
                if (mode==2) Drain();
            }
            if (pass) times[mode][pass-1]=std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-start).count();
            for (int i=0;i<count;++i) if (answers[i]!=live[i]) ++errors;
        }
        const DWORD_PTR previous=PinOtherCore();
        long long pinned[rounds]{};
        int pinnedLate=0;
        if (previous) {
            for (auto& value:pinned) {
                const auto start=Clock::now();
                Send();
                for (int i=0;i<count;++i) {
                    if (i<ready.load(std::memory_order_acquire)) answers[i]=replies[i];
                    else {
                        ++pinnedLate;
                        answers[i]=map.Solve(foreground,jobs[i]);
                    }
                }
                Drain();
                value=std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-start).count();
                for (int i=0;i<count;++i) if (answers[i]!=live[i]) ++errors;
            }
            SetThreadAffinityMask(worker.native_handle(),previous);
            std::sort(pinned,pinned+rounds);
            std::fprintf(log,"pinned_ns,%lld,%d,%d\n",pinned[rounds/2],pinnedLate,count*rounds);
        }
        for (auto& row:times) std::sort(row,row+rounds);
        std::fprintf(log,"batch_ns,%lld,%lld,%lld,%d,%d,%d\n",times[0][10],times[1][10],times[2][10],
            late,count*rounds,errors);
    }
};
inline std::unique_ptr<Batch> batch;
}
