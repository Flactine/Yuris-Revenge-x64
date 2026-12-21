// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#ifndef YR_ECS_RAILGUN_TRACE
#error Only for private railgun comparisons
#endif
#include <bit>
#include <cstdio>
#include <cstdlib>

namespace YR::ECS::RailProbe {
// World CRC includes particle IDs but not their complete render state.
// Compare the ordered children just before reverse deletion, only in probes.
struct Trace {
    FILE* out{};
    int frame{};
    unsigned systems{}, particles{}, expired{}, batched{};
    uint64_t hash{};
    Trace() {
        if (fopen_s(&out, "railgun.csv", "wx")) std::abort();
        std::fputs("frame,systems,particles,expired,hash,batched\n", out);
    }
    void Add(uint64_t v) { hash = (hash ^ v) * 1099511628211ull; }
    void Record(const DynamicVectorClass<ParticleClass*>& list, unsigned processed) {
        if (Frame < frame) std::abort();
        while (frame < Frame) {
            std::fprintf(out, "%d,%u,%u,%u,%llu,%u\n", frame, systems, particles, expired, hash, batched);
            if ((frame & 127) == 127 || frame == 2399) std::fflush(out);
            ++frame;
            systems = particles = expired = batched = 0;
            hash = 0;
        }
        ++systems;
        batched += processed;
        particles += list.Count();
        Add(list.Count());
        for (int i = 0; i < list.Count(); ++i) {
            const auto& p = *list[i];
            const auto pos = p.Get_Coord();
            Add(p.Fetch_ID());
            Add(pos.X); Add(pos.Y); Add(pos.Z);
            Add(std::bit_cast<uint32_t>(p.PrecisePosition.X));
            Add(std::bit_cast<uint32_t>(p.PrecisePosition.Y));
            Add(std::bit_cast<uint32_t>(p.PrecisePosition.Z));
            Add(std::bit_cast<uint32_t>(p.Speed));
            Add(std::bit_cast<uint64_t>(p.ColorAccum));
            Add(p.ColorIndex);
            Add(p.RemainingEC);
            Add(p.IsToDie);
            expired += p.IsToDie;
        }
    }
};
inline Trace trace;
inline unsigned processed{};
} // namespace YR::ECS::RailProbe
