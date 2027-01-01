// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <algorithm>
#include <cstdint>
#include <vector>

class HouseClass;

namespace YR::ECS {
// A position projection over House::Buildings. Sidebar and placement each keep one,
// while signal consumers keep one per queried house. Do not retain building
// pointers, live availability or answers from a module callback.
class BuildableSlots final {
    const HouseClass* owner{};
    std::vector<int> slots;
    int covered{};
    std::uint64_t revision{1};
public:
    struct Cursor {
        const int limit;
        int last = -1;
        std::size_t next{};
        std::uint64_t revision{};
        std::uint64_t roster{}; // A whole set of house projections may be retired mid-query.
    };

    bool Current(const HouseClass& house, const Cursor& cursor) const noexcept {
        return owner == &house && revision == cursor.revision;
    }

    void Reset(const HouseClass* selected = nullptr) {
        owner = selected;
        covered = 0;
        slots.clear();
        ++revision;
    }
    void Forget(const HouseClass* house) {
        if (house == owner) Reset();
    }

    void Edit(const HouseClass* house, int first, bool erased) {
        if (house != owner || first >= covered) return;
        ++revision;
        auto pos = std::lower_bound(slots.begin(), slots.end(), first);
        if (!erased) {
            // Replace, prepend, truncate or compact multiple duplicates.
            // Retain the prefix and revisit the changed suffix on demand.
            slots.erase(pos, slots.end());
            covered = first;
            return;
        }
        // Stable removal shifts exactly the later producers. A single pass
        // avoids reclassifying intervening houses, walls and other structures.
        auto dest = pos;
        if (pos != slots.end() && *pos == first) ++pos;
        while (pos != slots.end()) *dest++ = *pos++ - 1;
        if (dest != slots.end()) slots.pop_back();
        --covered;
    }

    template<class IsSource>
    int Next(const HouseClass& house, int count, Cursor& cursor, IsSource&& source) {
        if (owner != &house) Reset(&house);
        const int limit = (std::min)(count, cursor.limit);
        // Appends do not touch existing slots.
        // The first request after a restore or player switch classifies this
        // roster once; subsequent requests read only its unclassified tail.
        while (covered < limit) {
            if (source(covered)) slots.push_back(covered);
            ++covered;
        }
        if (cursor.revision != revision) {
            // A synchronous callback changed the list. Like the native loop,
            // resume at the next numeric position with the original upper bound.
            cursor.next = std::upper_bound(slots.begin(), slots.end(), cursor.last) - slots.begin();
            cursor.revision = revision;
        }
        if (cursor.next >= slots.size() || slots[cursor.next] >= limit) return -1;
        return cursor.last = slots[cursor.next++];
    }
};
}
