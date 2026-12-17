// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
#pragma once
#include "frame_cost.h"

namespace ApproachWalk {
enum class Leg : unsigned char { Target, Destination };

struct Query {
    short fromX, fromY, toX, toY;
    short startX, startY, endX, endY; // After bridge connection lookup.
    int zone;
    bool fromBridge, toBridge;
    Leg leg;
    bool operator==(Query const&) const = default;
};

// One synchronous candidate loop on one foot. No object pointers or paths
// survive in the scratch table. A nested loop disables reuse in both scopes.
class Cache {
    struct Entry {
        Query query;
        int distance;
    };
    static constexpr unsigned Slots = 512;
    struct Table {
        Entry entries[Slots];
        unsigned long long occupied[Slots / 64];
        Cache* owner;
    };
    Table* table = nullptr;
    bool enabled;
    const void* house = nullptr;
    double avoidance = 0;

    static unsigned Hash(Query const& q) {
        auto cell = [](short x, short y) {
            return static_cast<unsigned short>(x) | (static_cast<unsigned>(y) << 16);
        };
        unsigned h = cell(q.fromX, q.fromY) * 0x9e3779b1u + cell(q.toX, q.toY);
        h = (h ^ (h >> 16)) * 0x85ebca6bu + static_cast<unsigned>(q.leg);
        return h ^ (h >> 13);
    }

public:
    explicit Cache(bool allow = true) : enabled(allow) {}
    Cache(Cache const&) = delete;
    Cache& operator=(Cache const&) = delete;
    ~Cache() {
        if (table) table->owner = nullptr;
    }

    // The caller applies its own cutoff to the raw distance, including INT_MAX.
    // Verify is for differential tests and always returns the real search result.
    template<bool Verify = false, class Search>
    int Distance(Query const& q, const void* owner, double threat, Search search) {
        if (!table) {
            static_assert(Slots % 64 == 0);
            auto& scratch = Scratch();
            if (scratch.owner) {
                scratch.owner->enabled = false;
                enabled = false;
            } else if (enabled) {
                table = &scratch;
                table->owner = this;
                house = owner;
                avoidance = threat;
                for (auto& bits : table->occupied) bits = 0;
            }
        }
        if (!enabled || owner != house || threat != avoidance) {
            enabled = false;
            FrameCost::Add(FrameCost::ApproachWalkUntracked);
            return search();
        }

        // Bound collision cost. Never treat a hash match as a query match.
        const unsigned hash = Hash(q);
        for (unsigned n = 0; n < 16; ++n) {
            const unsigned index = (hash + n) & (Slots - 1);
            auto& bits = table->occupied[index / 64];
            const auto bit = 1ull << (index % 64);
            auto& entry = table->entries[index];
            if (!(bits & bit)) {
                const int distance = search();
                entry = {q, distance};
                bits |= bit;
                return distance;
            }
            if (entry.query == q) {
                FrameCost::Add(q.leg == Leg::Target ? FrameCost::ApproachTargetRepeats : FrameCost::ApproachDestRepeats);
                if constexpr (Verify) {
                    const int distance = search();
                    if (entry.distance != distance) FrameCost::Add(FrameCost::ApproachWalkMismatches);
                    return distance;
                }
                return entry.distance;
            }
        }
        FrameCost::Add(FrameCost::ApproachWalkUntracked);
        return search();
    }

private:
    static Table& Scratch() {
        static thread_local Table scratch{};
        return scratch;
    }
};

struct Request {
    Cache& cache;
    Leg leg;
};
}
