// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
#pragma once
#include <cstdint>

namespace YR::Navigation {
// A template is the run-length encoding of one unbent raw A* route.
// It says nothing about the passability of another vehicle's lane.
struct Corridor {
    static constexpr int Min = 8, Max = 64, Radius = 16;
    struct Key {
        std::uint64_t generation;
        int frame, house, speed, zone, dx, dy;
        bool operator==(const Key&) const = default;
    };
    struct Lane {
        Key key{};
        int x{}, y{}, length{}, facing{};
    };
    Lane lanes[16]{};

    static int Span(int dx, int dy) {
        if (dx < -Max || dx > Max || dy < -Max || dy > Max) return 0;
        int x = dx < 0 ? -dx : dx;
        int y = dy < 0 ? -dy : dy;
        if (x && y && x != y) return 0;
        int length = x ? x : y;
        return length >= Min ? length : 0;
    }
    Lane& Slot(const Key& key) {
        unsigned hash = unsigned(key.dx)*31u + unsigned(key.dy)*17u + unsigned(key.speed)*7u +
            unsigned(key.house)*3u + unsigned(key.zone);
        return lanes[(hash ^ (hash >> 5)) & 15];
    }
    bool Lookup(const Key& key, int x, int y, Lane& copy) {
        const auto& lane = Slot(key);
        if (!lane.length || lane.key != key ||
            x < lane.x-Radius || x > lane.x+Radius || y < lane.y-Radius || y > lane.y+Radius)
            return false;
        copy = lane;
        return true;
    }
    template<class Direction>
    void Learn(const Key& key, int x, int y, int length, int facing, const Direction* moves) {
        if (!length || length != Span(key.dx,key.dy)) return;
        for (int i=0; i<length; ++i)
            if (int(moves[i]) != facing) return;
        Slot(key) = {key,x,y,length,facing};
    }
};
inline Corridor corridors;
}
