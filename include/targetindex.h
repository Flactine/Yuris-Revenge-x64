// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "assert.h"
#include "bsearch.h"
#include <algorithm>
#include <vector>

class AbstractClass;
template<class INDEX, class T> class IndexClass;

namespace YR::Targets {
    struct Entry {
        int ID;
        mutable unsigned Sold : 1;
        unsigned PowerStamp : 31;
        AbstractClass* Data;
        unsigned long long Registration;

        bool operator<(const Entry& other) const { return ID < other.ID; }
        bool operator==(const Entry& other) const { return ID == other.ID; }
    };
    static_assert(sizeof(Entry) == 24);
}

// Runtime only. Keep increasing IDs contiguous and searchable. Registration
// zero marks a vacant slot (Data can be null even for a live registration).
template<> class IndexClass<int, AbstractClass *> {
public:
    using NodeElement = YR::Targets::Entry;

    bool Add_Index(int id, AbstractClass* object) {
#ifdef _DEBUG
        assert(!Is_Present(id));
#endif
        // Reclaim holes at capacity only when they pay for the linear copy.
        // Otherwise grow geometrically, even under alternating add/remove.
        if (nodes.size() == nodes.capacity() && live <= nodes.size() / 2) Compact();
        const bool ordered = nodes.empty() || nodes.back().ID < id;
        nodes.push_back({id, false, NextPowerStamp(id, object), object, ++serial});
        sorted &= ordered;
        ++live;
        return true;
    }
    bool Remove_Index(int id) {
        const auto* entry = Find_Index(id);
        if (!entry) return false;
        auto& slot = nodes[entry - nodes.data()];
        slot = {id, false, 0, nullptr, 0};
        if (!--live) {
            nodes.clear();
            first = 0;
            sorted = true;
        } else {
            // Each end slot is skipped at most once during a deletion batch.
            while (!nodes.back().Registration) nodes.pop_back();
            while (!nodes[first].Registration) ++first;
        }
        return true;
    }
    const NodeElement* Find_Index(int id) const {
        if (!live) return nullptr;
        // IDs issued together are often consecutive. Vacancies keep their
        // positions, so one verified probe works even during FIFO retirement.
        // Gaps from other object types and out-of-order loads are legal.
        const unsigned offset = unsigned(nodes.back().ID) - unsigned(id);
        if (offset < nodes.size()) {
            const auto& candidate = nodes[nodes.size() - 1 - offset];
            if (candidate.ID == id && candidate.Registration) return &candidate;
        }
        if (!sorted) Order();
        const auto* entry = Binary_Search(nodes.data() + first,
            int(nodes.size() - first), NodeElement{id, false, 0, nullptr, 0});
        return entry && entry->Registration ? entry : nullptr;
    }
    bool Is_Present(int id) const { return Find_Index(id) != nullptr; }
    AbstractClass* operator[](int id) const {
        const auto* n = Find_Index(id);
        return n ? n->Data : nullptr;
    }
    int Count() const { return static_cast<int>(live); }
    // Within a presentation batch, matching both this sequence and Count()
    // proves that no Add, Remove or nonempty Clear has changed registration.
    // Sorting and compaction preserve both. No new per-object data or writes.
    unsigned long long RegistrationSequence() const noexcept { return serial; }
    // The command stream starts over only when all three queues retire.
    // Emptying or compacting the target table must never restart it.
    void ResetPowerCommands() { lastPowerStamp = 0; }
    unsigned PowerSequence() const { return lastPowerStamp; }
    AbstractClass* Fetch_By_Position(int pos) const { return At(pos).Data; }
    int Fetch_ID_By_Position(int pos) const { return At(pos).ID; }
    void Clear() {
        std::vector<NodeElement>().swap(nodes);
        first = live = 0;
        sorted = true;
    }
private:
    inline static unsigned long long serial{};
    mutable std::vector<NodeElement> nodes;
    size_t live{};
    mutable size_t first{};
    mutable bool sorted = true;
    unsigned lastPowerStamp{};
    unsigned NextPowerStamp(int id, const AbstractClass* object);

    void Compact() const {
        if (live == nodes.size()) return;
        std::erase_if(nodes, [](const NodeElement& n) { return !n.Registration; });
        first = 0;
    }
    void Order() const {
        if (sorted) return;
        // Restores and reassigned IDs can reuse a hole's key. Discard dead
        // entries before sorting that batch once at its first ordered read.
        Compact();
        std::sort(nodes.begin(), nodes.end());
        sorted = true;
    }
    const NodeElement& At(int pos) const {
        assert(unsigned(pos) < live);
        Order();
        // Scenario teardown always consumes the minimum live ID.
        if (!pos) return nodes[first];
        Compact();
        return nodes[pos];
    }
};
