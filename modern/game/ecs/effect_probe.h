// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#ifndef YR_ECS_EFFECT_PROBE
#error Only the isolated offline ECS fixture may include this probe
#endif
#include <bit>
#include <cstdio>

namespace YR::ECS::EffectsProbe {
struct Trace {
    FILE* file{};
    bool optimized{};
    int frame{};
    unsigned calls{}, events{}, rebuilds{}, layers{}, active{};
    uint64_t hash{};

    Trace() {
        char mode[32]{};
        const auto n=GetEnvironmentVariableA("YR_ECS_TEST",mode,sizeof mode);
        if (!n || n>=sizeof mode || strncmp(mode,"trace-",6)) std::abort();
        optimized=strcmp(mode,"trace-native")!=0;
        if (fopen_s(&file,"ecs.csv","wx")) std::abort();
        std::fputs("frame,calls,events,rebuilds,layers,active,hash\n",file);
    }
    void Begin() {
        // Preplaced units can enter before the catalog is bound. Keep zero
        // samples for frames with no recipients, including the initial gap.
        if (Frame<frame) std::abort();
        while (frame<Frame) {
            std::fprintf(file,"%d,%u,%u,%u,%u,%u,%llu\n",frame,calls,events,rebuilds,layers,active,hash);
            if ((frame&127)==127) std::fflush(file);
            ++frame;
            calls=events=rebuilds=layers=active=0;
            hash=0;
        }
    }
    void Add(uint64_t v) { hash=hash*1099511628211ull+v; }
};
inline Trace trace;
inline void Rebuilt(size_t count) {
    trace.Begin();
    ++trace.rebuilds;
    trace.layers+=unsigned(count);
}

// Observe the same point on every update, including sleeping recipients.
// Never hash object addresses, structure padding or derived input caches.
template<class State>
inline void Observe(const TechnoClass& u,const State& p,unsigned event) {
    auto& t=trace;
    t.Begin();
    ++t.calls;
    if (event) ++t.events;
    t.active+=p.activeTypes;
    t.Add(u.Fetch_ID()); t.Add(event); t.Add(p.activeTypes); t.Add(p.due);
    t.Add(p.dirty); t.Add(p.previewed); t.Add(p.effects.size());
    const auto& f=p.factors;
    for (double v:{f.speed,f.firepower,f.armor,f.rof,f.experience}) t.Add(std::bit_cast<uint64_t>(v));
    t.Add(f.cloak); t.Add(f.blocked);
    for (const auto& e:p.effects) {
        for (char c:e.id) { if (!c) break; t.Add(uint8_t(c)); }
        t.Add(e.start); t.Add(e.end); t.Add(e.channel); t.Add(e.invoker); t.Add(e.origin);
        t.Add(e.shots); t.Add(e.hits); t.Add(e.applied);
    }
    for (auto status:p.low) t.Add(status);
}
} // namespace YR::ECS::EffectsProbe
