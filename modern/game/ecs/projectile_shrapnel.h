// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "coord.h"
#include "geometry.h"
#include "velocity.h"
#include <climits>
#include <cstdint>
#include <optional>
#include <unordered_map>

namespace YR::ECS {
// One impact only. No list of candidates survives a child launch: the
// next cell may have changed while the previous child was placed.
struct ShrapnelVolley {
    enum class Result { Skip, Fired, Stop };

    template<class Distance>
    static int Count(int configured, bool hasSource, Distance distance) {
        if (configured >= 0) return configured;
        if (!hasSource) return 3;
        // INT_MIN cannot be negated into a valid native fragment count.
        if (configured == INT_MIN) return 0;
        const int left = -configured - distance()/CELL_LEPTON;
        return left > 0 ? left : 0;
    }

    static bool DefaultSpawn(bool occupied, bool building) { return occupied && !building; }

    template<class T>
    static bool Candidate(const T* object, const T* source) {
        return object && object != source && object->IsActive && !object->IsInLimbo;
    }

    struct Building {
        const void* address;
        std::uint64_t registration;
        bool operator==(const Building&) const = default;
    };

    // The primary building is always excluded. Only a successful launch
    // consumes a footprint. An object in a recycled slot has a new identity.
    explicit ShrapnelVolley(int policy) : unique((policy & 2) != 0) {}
    bool Blocked(Building key, Building primary) const {
        if (key == primary) return true;
        if (!unique) return false;
        if (key == first) return true;
        if (!others) return false;
        const auto it = others->find(key.address);
        return it != others->end() && it->second == key.registration;
    }
    void Remember(Building key) {
        if (!unique) return;
        if (!first.address) first = key;
        else {
            if (!others) others.emplace();
            others->insert_or_assign(key.address,key.registration);
        }
    }

    static TVelocity3D<double> Velocity(const Coord& start, const Coord& end, int speed, bool ground) {
        TVelocity3D<double> v(0.,0.,0.);
        v.Set_Yaw(::Direction(start,end));
        // Preserve the two native sequences, including their rounding.
        if (ground) v.Set_Speed(speed);
        v.Set_Pitch(DirType(DIR_NE));
        if (!ground) v.Set_Speed(speed);
        return v;
    }

    template<class Cells, class TryObject, class Center, class Draw, class TryCell>
    static void Fire(int count, Cells& cells, TryObject attempt, Center center, Draw draw, TryCell fallback) {
        int fired = 0;
        Cell next;
        while (fired < count && cells.Next(next)) {
            const auto result = attempt(next,fired);
            if (result == Result::Stop) return;
            if (result == Result::Fired) ++fired;
        }
        // A failed object launch leaves its slot available. A failed ground
        // launch spends it. Never reroll an invalid cell, even at a map edge.
        for (; fired < count; ++fired) {
            Cell cell = center();
            cell.X += draw(-2,2);
            cell.Y += draw(-2,2);
            if (fallback(cell) == Result::Stop) return;
        }
    }

private:
    bool unique;
    Building first{};
    std::optional<std::unordered_map<const void*,std::uint64_t>> others;
};
}
