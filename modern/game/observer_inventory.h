// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>
#include <unordered_map>
#include <vector>

namespace GameExtensions::ObserverCards {
inline constexpr int MaxCards = 8, Pitch = 62, RowHeight = 51, Header = 23;

// Screen pixels, including the left-hand sidebar offset. The rendered map
// may be larger or smaller than this viewport at non-native zoom levels.
struct PanelLayout {
    int x{}, y{}, width{}, height{}, capacity{};
    static constexpr PanelLayout Make(int left, int top, int span, int height, bool expanded) {
        constexpr int margin = 8;
        if (span < 146 || height < Header + 2*RowHeight + 2*margin) return {};
        const int slots = (span - 2*margin) / Pitch;
        const int count = slots < MaxCards ? slots : MaxCards;
        const int width = expanded ? count * Pitch : 2 * Pitch;
        return {left + (span-width)/2, top + margin, width, Header + (expanded ? 2*RowHeight : 0), count};
    }
};
// One per displayed type. Epoch changes invalidate all icons at once on
// player changes or a new simulation frame, including the cancelled ones.
struct Clock {
    std::uint64_t epoch{};
    int value{};
    bool Observe(std::uint64_t current, int stage) {
        if (epoch != current) {
            epoch = current;
            value = stage;
            return true;
        }
        if (stage > value) value = stage;
        return false;
    }
    int Read(std::uint64_t current) const { return epoch && epoch == current ? value : -1; }
};
// Derived HUD state. Only IDs and counts survive a placement notification.
// A dense list supports paged display without iterating over hidden types.
struct Inventory {
    struct Stack { int type{}, count{}; };
    struct Row {
        std::vector<Stack> items;
        std::unordered_map<int,int> positions;
        int Count(int type) const {
            const auto it = positions.find(type);
            return it == positions.end() ? 0 : items[it->second].count;
        }
        void Add(int type) {
            const auto [p,fresh] = positions.try_emplace(type,int(items.size()));
            if (fresh) items.push_back({type,1});
            else ++items[p->second].count;
        }
        void Drop(int type) {
            const auto p = positions.find(type);
            if (p == positions.end()) return;
            const int index = p->second;
            if (--items[index].count) return;
            items[index] = items.back();
            positions[items[index].type] = index;
            items.pop_back();
            positions.erase(p);
        }
    };
    struct House { Row rows[2]; };
    struct Item {
        int owner, type, row;
        bool operator==(const Item&) const = default;
    };
    std::unordered_map<int,House> houses;
    std::unordered_map<int,Item> objects;
    void Remove(int id) {
        const auto p = objects.find(id);
        if (p == objects.end()) return;
        const auto item = p->second;
        houses[item.owner].rows[item.row].Drop(item.type);
        objects.erase(p);
    }
    void Place(int id, int owner, int type, bool building) {
        if (id <= 0) return;
        if (owner < 0 || type < 0) { Remove(id); return; }
        const Item item{owner,type,int(building)};
        auto [p,fresh] = objects.try_emplace(id,item);
        if (!fresh) {
            if (p->second == item) return;
            const auto old = p->second;
            houses[old.owner].rows[old.row].Drop(old.type);
            p->second = item;
        }
        houses[owner].rows[item.row].Add(type);
    }
};
}
