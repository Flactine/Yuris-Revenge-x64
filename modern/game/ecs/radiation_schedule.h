// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "deadline_heap.h"
#include <unordered_map>

class RadSiteClass;

namespace YR::ECS {
// RadTimeLeft advances at the radiation pass. The two CDTimers advance at
// Frame changes, which can straddle a spawn, save or manual scenario step.
// Index both clocks and merge only due heads, once, in reverse site order.
class RadiationSchedule final {
    struct Slot {
        RadSiteClass* site{};
        std::uint64_t order{};
        std::int64_t due{};
        std::size_t position = std::size_t(-1);
    };
    struct Clocks {
        Slot lifetime, decay;
        std::uint32_t constant{}, weight{};
    };
    std::unordered_map<const RadSiteClass*, Clocks> clocks;
    DeadlineHeap<Slot, true> lifetimes, decays;
    std::uint64_t last{};
    std::int64_t pass{};
    bool running{};

    // The per-field sample is state + weight * turns_left. Collect its
    // constant and slope on real writes, then account for every idle owner
    // with a single multiply at sync. A saved world can restart at pass 0:
    // the local pass origin cancels out. Only unsigned arithmetic wraps.
    std::uint32_t constant{}, weight{};
    void Withdraw(Clocks& c) noexcept {
        constant-=c.constant;
        weight-=c.weight;
        c.constant=c.weight=0;
    }
public:
    std::uint32_t Sample() const noexcept {
        return constant-weight*std::uint32_t(pass);
    }
    void Register(RadSiteClass* site) {
        const Slot slot{site,++last};
        clocks.emplace(site,Clocks{slot,slot});
    }
    void Suspend(RadSiteClass* site) noexcept {
        const auto it = clocks.find(site);
        if (it == clocks.end()) return;
        Withdraw(it->second);
        lifetimes.Remove(it->second.lifetime);
        decays.Remove(it->second.decay);
    }
    void Remove(RadSiteClass* site) noexcept {
        Suspend(site);
        clocks.erase(site);
        if (clocks.empty() && !running) {
            pass = 0;
            last = 0;
        }
    }
    void Set(RadSiteClass* site, int remaining, int frame, int delay, std::uint32_t state=0) {
        const auto it = clocks.find(site);
        if (it == clocks.end()) return;
        auto& c = it->second;
        Withdraw(c);
        lifetimes.Set(c.lifetime,pass + (remaining > 0 ? remaining : 0));
        if (remaining>0) {
            c.weight=(state<<1)|1u;
            c.constant=state+c.weight*std::uint32_t(c.lifetime.due);
            constant+=c.constant;
            weight+=c.weight;
        }
        if (delay < 0) decays.Remove(c.decay);
        else decays.Set(c.decay,std::int64_t(frame) + (running && !delay ? 1 : delay));
    }
    int Remaining(const RadSiteClass* site, int fallback) const noexcept {
        const auto it = clocks.find(site);
        if (it == clocks.end() || it->second.lifetime.position == std::size_t(-1)) return fallback;
        const auto end = it->second.lifetime.due;
        return end > pass ? int(end-pass) : 0;
    }
    template<class Step>
    int Run(int frame, Step&& step) {
        if (running || clocks.empty()) return 0;
        running = true;
        struct Finish { bool& flag; ~Finish() { flag = false; } } finish{running};
        ++pass;
        int count = 0;
        for (;;) {
            auto* end = lifetimes.Due(pass);
            auto* tick = decays.Due(frame);
            if (!end && !tick) break;
            auto* site = (!tick || (end && end->order >= tick->order)) ? end->site : tick->site;
            auto& c = clocks.at(site);
            const int left = int(c.lifetime.due-pass);
            Withdraw(c);
            lifetimes.Remove(c.lifetime);
            decays.Remove(c.decay);
            ++count;
            // The callback either retires the object or arms both clocks.
            // Never borrow the old entry across a synchronous destruction.
            step(*site,left);
        }
        return count;
    }
};
}
