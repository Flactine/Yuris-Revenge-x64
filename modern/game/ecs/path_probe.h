// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#ifndef YR_ECS_PATH_TRACE
#error Only the private path comparison may include this probe
#endif
#include <cstdio>
#include <cstdlib>

namespace YR::ECS::PathProbe {
// Diagnostic only. Record inputs and the complete ordered output, including
// failed requests. No candidate or command walk is added to timed binaries.
struct Trace {
    FILE* out{};
    int frame{};
    unsigned calls{}, routes{}, nodes{}, checks{}, avoidance{}, blocks{};
    uint64_t hash{};
    Trace() {
        if (fopen_s(&out, "paths.csv", "wx")) std::abort();
        std::fputs("frame,calls,routes,nodes,checks,avoidance,blocks,hash\n", out);
    }
    void Add(unsigned value) { hash = hash * 1099511628211ull + value; }
    void Add(Cell cell) { Add(cell.X); Add(cell.Y); }
    void Begin(int id, Cell from, Cell to, int limit, int zone, int avoid) {
        if (Frame < frame) std::abort();
        while (frame < Frame) {
            std::fprintf(out, "%d,%u,%u,%u,%u,%u,%u,%llu\n", frame, calls, routes, nodes,
                         checks, avoidance, blocks, hash);
            if ((frame & 127) == 127) std::fflush(out);
            ++frame;
            calls = routes = nodes = checks = avoidance = blocks = 0;
            hash = 0;
        }
        ++calls;
        Add(id); Add(from); Add(to); Add(limit); Add(zone); Add(avoid);
    }
    void Finish(const PathStruct* path) {
        Add(path ? path->Length : 0);
        if (!path) return;
        ++routes;
        Add(path->Start); Add(path->Cost);
        if (path->Length <= 0 || path->Length > AStarPathResult::MaxLength) std::abort();
        for (int i = 0; i < path->Length; ++i) Add(path->Command[i]);
    }
};
inline Trace trace;
} // namespace YR::ECS::PathProbe
