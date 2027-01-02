// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#ifndef YR_ECS_SHIELD_PROBE
#error Only the isolated offline ECS fixture may include this probe
#endif
#include "game/ecs/lifetime.h"
#include "game/ecs/shield_deadlines.h"
#include "game/extensions/rules_session.h"
#include <cstdio>

namespace YR::ECS::Probe {
inline ShieldTimers<false> timers;
using Binding = Lifetime<timers>;

struct Settings {
    bool indexed{}, repeat{}, trace{};
    FILE* output{};
    Settings() {
        char mode[32]{};
        GetEnvironmentVariableA("YR_ECS_TEST", mode, sizeof mode);
        indexed = strstr(mode, "index") != nullptr;
        repeat = strstr(mode, "repeat") != nullptr;
        trace = strstr(mode, "trace") != nullptr;
        if (indexed && !Binding::Install(27)) std::abort();
        if (trace) {
            if (fopen_s(&output, "ecs.csv", "wx")) std::abort();
            std::fputs("frame,calls,damage,fast,changes,hash,active,candidates,misses\n", output);
        }
    }
};
inline Settings settings;

struct Sample {
    int frame = -1;
    unsigned calls{}, damage{}, fast{}, changes{}, candidates{}, misses{};
    std::uint64_t hash{};
    void Add(unsigned v) { hash = hash * 1099511628211ull + v; }
};
inline Sample sample;
inline volatile unsigned observed;

// Replay only the read-only fast predicate. Amplification is measured
// separately. Never repeat Tick, Damage, profile binding or recovery.
__declspec(noinline) inline bool Fast(const TechnoClass& u) {
    if (u.IsInLimbo || u.Strength <= 0 || !GameExtensions::RulesActive()) return true;
    const auto* t = u.Techno_Type_Class();
    if (!t) return true;
    const int key = 1 + int(t->Fetch_RTTI()) + 256 * int(t->Fetch_Heap_ID());
    return u.ShieldProfile == key && (!u.ShieldDeadline() || u.ShieldDeadline() > Frame);
}

inline void BeginFrame() {
    if (settings.trace && sample.frame >= 0) {
        std::fprintf(settings.output, "%d,%u,%u,%u,%u,%llu,%zu,%u,%u\n",
            sample.frame, sample.calls, sample.damage, sample.fast, sample.changes,
            sample.hash, timers.Size(), sample.candidates, sample.misses);
        if ((sample.frame & 127) == 127) std::fflush(settings.output);
    }
    sample = Sample{Frame};
    if (settings.indexed && Binding::Active()) {
        timers.VisitDue(Frame, [](Entity) { ++sample.candidates; });
        observed = sample.candidates;
    }
}

// Observe native writes in their original order. There is no simulation
// callback from the list. Same-frame hit/expiry ordering belongs to Tick.
class Call {
    TechnoClass& unit;
    int due;
public:
    Call(TechnoClass& u, bool damage) : unit(u), due(u.ShieldDeadline()) {
        if (sample.frame != Frame) BeginFrame();
        if (!damage && settings.repeat && Fast(u)) {
            unsigned sum = 0;
            for (int i = 0; i < 64; ++i) sum += Fast(u);
            observed = sum;
        }
        if (!settings.trace) return;
        ++sample.calls;
        sample.damage += damage;
        sample.fast += !damage && Fast(u);
        sample.Add(damage);
        sample.Add(u.Fetch_ID());
        sample.Add(u.ShieldProfile);
        sample.Add(u.ShieldData.HP);
        sample.Add(due);
        if (settings.indexed) {
            if (!Binding::Active()) ++sample.misses;
            const auto* stored = timers.Get(Common::Reference(u));
            const int expected = u.IsInLimbo || u.Strength <= 0 ? 0 : due;
            if ((stored ? *stored : 0) != expected) ++sample.misses;
        }
    }
    ~Call() {
        if (settings.indexed && due != unit.ShieldDeadline() && Binding::Active())
            timers.Sync(Common::Reference(unit), unit);
        if (!settings.trace) return;
        sample.changes += due != unit.ShieldDeadline();
        sample.Add(unit.ShieldProfile);
        sample.Add(unit.ShieldData.HP);
        sample.Add(unit.ShieldDeadline());
    }
};
} // namespace YR::ECS::Probe
