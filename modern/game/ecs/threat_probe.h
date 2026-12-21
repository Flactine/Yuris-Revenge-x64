// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#ifndef YR_ECS_THREAT_TRACE
#error Only the private threat comparison may include this probe
#endif
#include <cstdio>

namespace YR::ECS::ThreatProbe {
#ifdef YR_ECS_THREAT_BATCH
inline unsigned batches{}, skipped{};
inline void Batch(unsigned count) {
    ++batches;
    skipped += count;
}
#endif
// Record ordered input and output only in the two diagnostic executables.
// The separate cost comparison links neither this file nor these counters.
struct Trace {
    FILE* out{};
    int frame{};
    unsigned local{}, global{}, cells{}, candidates{}, hits{};
    uint64_t hash{};
    Trace() {
        if (fopen_s(&out, "targets.csv", "wx")) std::abort();
        std::fputs("frame,local,global,cells,candidates,hits,hash", out);
#ifdef YR_ECS_THREAT_BATCH
        std::fputs(",batches,skipped", out);
#endif
        std::fputc('\n', out);
    }
    void Add(unsigned v) { hash = hash * 1099511628211ull + v; }
    void Tick() {
        if (Frame < frame) std::abort();
        while (frame < Frame) {
            std::fprintf(out, "%d,%u,%u,%u,%u,%u,%llu", frame, local, global, cells, candidates, hits, hash);
#ifdef YR_ECS_THREAT_BATCH
            std::fprintf(out, ",%u,%u", batches, skipped);
            batches = skipped = 0;
#endif
            std::fputc('\n', out);
            if ((frame & 127) == 127) std::fflush(out);
            ++frame;
            local = global = cells = candidates = hits = 0;
            hash = 0;
        }
    }
};
inline Trace trace;

struct Scan {
    const ObjectClass* const& best;
    const int& score;
    Scan(int id, ThreatType method, const ObjectClass* const& target, const int& value)
        : best(target), score(value) {
        trace.Tick();
        if (method & (THREAT_AREA | THREAT_RANGE)) ++trace.local;
        else ++trace.global;
        trace.Add(id);
        trace.Add(unsigned(method));
    }
    ~Scan() {
        trace.Add(best ? best->Fetch_ID() : 0);
        trace.Add(score);
    }
};
} // namespace YR::ECS::ThreatProbe
