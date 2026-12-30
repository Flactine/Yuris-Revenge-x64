// SPDX-License-Identifier: GPL-3.0-or-later
// Included by tag.cpp after the native tag, trigger and event classes.
#include "variable_clocks.h"
#include <cstdint>
#include <map>
#include <unordered_map>
#include <vector>

namespace YR::ECS::VariableClocks {
namespace {
using Key = std::pair<bool, int>;
using ClockOrder = std::uint64_t;
using Routes = std::map<std::pair<Key, ClockOrder>, TagClass*>;

struct Directory {
    // Each tag has at most one row per variable, even across a chain of
    // triggers. The native chain decides which timers to reset, in order.
    Routes routes;
    std::unordered_map<const TagClass*, std::vector<Routes::iterator>> links;
    ClockOrder next{};
    bool ready{};

    void Append(TagClass& tag) {
        const auto ordinal = next++;
        for (auto* node = tag.Trigger; node; node = node->LinkedTo) {
            if (!node->Class) continue;
            auto* first = node->Class->FirstEvent;
            if (!first || !first->Next) continue;
            // A variable and a clock must belong to the SAME trigger.
            auto* clock = first;
            while (clock && clock->Event != TEVENT_TIME && clock->Event != TEVENT_RANDOM_TIME)
                clock = clock->Next;
            if (!clock) continue;
            for (auto* e = first; e; e = e->Next) {
                const bool global = e->Event == TEVENT_GLOBAL_SET || e->Event == TEVENT_GLOBAL_CLEAR;
                if (!global && e->Event != TEVENT_LOCAL_SET && e->Event != TEVENT_LOCAL_CLEAR) continue;
                const Key key{global, e->Data.Value};
                auto [row, inserted] = routes.try_emplace(std::make_pair(key, ordinal), &tag);
                if (inserted) links[&tag].push_back(row);
            }
        }
    }
};
Directory& State() { static Directory index; return index; }
}

void Invalidate() {
    auto& index = State();
    if (!index.ready) return;
    index.ready = false;
    index.links.clear();
    index.routes.clear();
    index.next = 0;
}

void Added(TagClass& tag) {
    auto& index = State();
    if (index.ready) index.Append(tag);
}

void Removed(const TagClass& tag) {
    auto& index = State();
    if (!index.ready || index.links.empty()) return;
    const auto attached = index.links.find(&tag);
    if (attached == index.links.end()) return;
    for (const auto row : attached->second) index.routes.erase(row);
    index.links.erase(attached);
}

void Changed(bool global, int variable) {
    auto& index = State();
    if (!index.ready) {
        // Worlds that never change a variable never build this directory.
        // Include object-only tags as well as general, map and house tags.
        for (int i = 0; i < Tags.Count(); ++i)
            if (auto* tag = Tags[i]) index.Append(*tag);
        index.ready = true;
    }
    const Key key{global, variable};
    // Timer reset only reads native conditions, sets timer bits and draws
    // the scenario RNG. No actions, callbacks or edits occur within this loop.
    for (auto it = index.routes.lower_bound({key, 0});
        it != index.routes.end() && it->first.first == key; ++it) {
        auto* const tag = it->second;
        if (!tag->Trigger) continue;
        if (global) tag->Timer_Global_Reset(variable);
        else tag->Timer_Local_Reset(variable);
    }
}
}

void ObjectLinks::Changed(const TagClass* receiver) {
    Changed(static_cast<const AbstractClass*>(receiver));
    if (receiver->Trigger) YR::ECS::VariableClocks::Invalidate();
    else YR::ECS::VariableClocks::Removed(*receiver);
}

void ObjectLinks::Changed(const TriggerClass* receiver) {
    Changed(static_cast<const AbstractClass*>(receiver));
    YR::ECS::VariableClocks::Invalidate();
}
