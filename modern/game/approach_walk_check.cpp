// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
#include "approach_walk.h"
#include <climits>
#include <cstdio>

#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "failed line %d: %s\n", __LINE__, #x); return 1; } } while (false)

int main() {
    using namespace ApproachWalk;
    using namespace FrameCost;
    constexpr Query base{-1, 3, 8, 2, -1, 3, 9, 2, 4, false, true, Leg::Target};
    int calls = 0, owner = 0, other = 0;
    auto run = [&](Cache& cache, const Query& q, int result) {
        return cache.Distance(q, &owner, 0.5, [&] { ++calls; return result; });
    };
    {
        // Reuse is independent of profiling. Apply the caller's threshold after lookup.
        Cache cache;
        CHECK(run(cache, base, 17) > 16);
        CHECK(run(cache, base, 99) <= 17 && calls == 1);
        CHECK(!metrics[ApproachTargetRepeats]);
    }
    active = true;
    {
        Cache cache;
        CHECK(run(cache, base, INT_MAX) == INT_MAX);
        CHECK(run(cache, base, 2) == INT_MAX && calls == 2);
        auto q = base;
        q.fromBridge = true;
        CHECK(run(cache, q, 6) == 6);
        q = base;
        q.toBridge = false;
        CHECK(run(cache, q, 7) == 7);
        q = base;
        ++q.zone;
        CHECK(run(cache, q, 8) == 8);
        q = base;
        ++q.startY;
        CHECK(run(cache, q, 9) == 9);
        q = base;
        ++q.endX;
        CHECK(run(cache, q, 10) == 10);
        q = base;
        q.leg = Leg::Destination;
        CHECK(run(cache, q, 11) == 11);
        CHECK(run(cache, q, 12) == 11 && calls == 8);
        CHECK(run(cache, {8, 2, -1, 3, 9, 2, -1, 3, 4, true, false, Leg::Target}, 13) == 13);
        CHECK(metrics[ApproachTargetRepeats] == 1 && metrics[ApproachDestRepeats] == 1);
        // Verification mode recomputes instead of masking a different raw distance.
        CHECK(cache.Distance<true>(q, &owner, 0.5, [] { return 12; }) == 12);
        CHECK(metrics[ApproachWalkMismatches] == 1);
        {
            Cache nested;
            CHECK(run(nested, base, 3) == 3 && run(nested, base, 4) == 4);
        }
        CHECK(run(cache, base, 14) == 14 && metrics[ApproachWalkUntracked] == 3);
    }
    {
        Cache disabled(false);
        CHECK(run(disabled, base, 1) == 1 && run(disabled, base, 2) == 2);
    }
    {
        Cache cache;
        CHECK(run(cache, base, 1) == 1);
        CHECK(cache.Distance(base, &other, 0.5, [] { return 2; }) == 2);
        CHECK(run(cache, base, 3) == 3);
    }
    {
        Cache cache;
        CHECK(run(cache, base, 1) == 1);
        CHECK(cache.Distance(base, &owner, 1, [] { return 2; }) == 2);
        CHECK(run(cache, base, 3) == 3);
    }
    {
        Cache cache;
        auto q = base;
        // Same input endpoints, different adjusted endpoints, identical hash.
        for (int i = 0; i < 17; ++i) {
            q.endX = base.endX + i;
            CHECK(run(cache, q, i) == i);
        }
        CHECK(run(cache, q, 77) == 77 && run(cache, base, 88) == 0);
    }
    {
        Cache sample;
        calls = 0;
        const auto target = metrics[ApproachTargetRepeats], dest = metrics[ApproachDestRepeats];
        for (short i = 0; i < 98; ++i) {
            short x = i % 27;
            CHECK(run(sample, {x, 3, 8, 2, x, 3, 8, 2, 4, false, false, Leg::Target}, INT_MAX) == INT_MAX);
            CHECK(run(sample, {5, 4, x, 3, 5, 4, x, 3, 4, false, false, Leg::Destination}, x) == x);
        }
        CHECK(calls == 54 && metrics[ApproachTargetRepeats] == target + 71 &&
            metrics[ApproachDestRepeats] == dest + 71);
    }
    return 0;
}
