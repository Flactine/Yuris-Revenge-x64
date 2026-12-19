// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <windows.h>
#include <atomic>
#include <cstdio>

namespace FrameCost::Local {
// Opt-in profiling of this game's own drawing thread. An epoch change
// discards samples taken across a draw boundary. No stack or memory dump.
class DrawSampler {
    HANDLE stop{}, thread{}, worker{};
    unsigned interval{};
    void *host{}, *display{}, *policy{};
    std::atomic<unsigned> epoch{};
    struct Counts {
        unsigned game{}, display{}, policy{}, other{}, unknown{}, failed{}, raced{};
        long long pause{};
    } counts;
    SRWLOCK lock=SRWLOCK_INIT;
    static void* Image(const void* p) {
        MEMORY_BASIC_INFORMATION info{};
        return p && VirtualQuery(p,&info,sizeof info) && info.Type==MEM_IMAGE ? info.AllocationBase : nullptr;
    }
    static DWORD WINAPI Run(void* raw) {
        auto& s=*static_cast<DrawSampler*>(raw);
        while (WaitForSingleObject(s.stop,s.interval)==WAIT_TIMEOUT) {
            const auto id=s.epoch.load();
            if (!(id&1)) continue;
            CONTEXT ctx{};
            ctx.ContextFlags=CONTEXT_CONTROL;
            const auto begin=Now();
            const auto previous=SuspendThread(s.thread);
            // Do not take locks, allocate, log or query modules while paused.
            const bool read=previous==0 && GetThreadContext(s.thread,&ctx);
            const bool stale=s.epoch.load()!=id;
            if (previous!=DWORD(-1)) ResumeThread(s.thread);
            const auto elapsed=Now()-begin;
            const auto base=read && !stale ? Image(reinterpret_cast<const void*>(ctx.Rip)) : nullptr;
            AcquireSRWLockExclusive(&s.lock);
            auto& c=s.counts;
            c.pause+=elapsed;
            if (stale || s.epoch.load()!=id) ++c.raced;
            else if (!read) ++c.failed;
            else if (!base) ++c.unknown;
            else if (base==s.host) ++c.game;
            else if (base==s.display) ++c.display;
            else if (base==s.policy) ++c.policy;
            else ++c.other;
            ReleaseSRWLockExclusive(&s.lock);
        }
        return 0;
    }
public:
    bool Start(unsigned ms,const void* displayEntry,const void* policyEntry) {
        interval=ms;
        host=GetModuleHandleW(nullptr);
        display=Image(displayEntry);
        policy=Image(policyEntry);
        epoch.store(0);
        counts={};
        stop=CreateEventW(nullptr,TRUE,FALSE,nullptr);
        if (stop && DuplicateHandle(GetCurrentProcess(),GetCurrentThread(),GetCurrentProcess(),&thread,
                THREAD_SUSPEND_RESUME|THREAD_GET_CONTEXT,FALSE,0))
            worker=CreateThread(nullptr,0,Run,this,0,nullptr);
        if (!worker) Stop();
        return worker!=nullptr;
    }
    void Enter() { epoch.fetch_add(1); }
    void Leave() { epoch.fetch_add(1); }
    void Report(FILE* output,long long frequency) {
        if (!worker) return;
        AcquireSRWLockExclusive(&lock);
        auto c=counts;
        counts={};
        ReleaseSRWLockExclusive(&lock);
        const auto n=c.game+c.display+c.policy+c.other+c.unknown;
        std::fprintf(output,"performance-render: state=%s samples=%u game=%u display-provider=%u policy-provider=%u other=%u unknown=%u failed=%u raced=%u pause_us=%.2f\n",
            n ? "active" : "pending",n,c.game,c.display,c.policy,c.other,c.unknown,c.failed,c.raced,1e6*c.pause/frequency);
    }
    void Stop() {
        if (worker) {
            SetEvent(stop);
            WaitForSingleObject(worker,INFINITE);
            CloseHandle(worker);
        }
        if (thread) CloseHandle(thread);
        if (stop) CloseHandle(stop);
        worker=thread=stop=nullptr;
        host=display=policy=nullptr;
    }
};
}
