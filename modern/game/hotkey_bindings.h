// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <algorithm>
#include <string>
#include <memory>
#include <unordered_map>
#include <vector>

namespace YR::Input {
template<class Command> class Bindings {
public:
    using Group = std::vector<const Command*>;
    using Snapshot = std::shared_ptr<const Group>;
    struct Entry { int key; const Command* command; };
    struct Match {
        Snapshot group;
        int key{};
        bool protectedOnly{};
        template<class Visit> void Each(Visit&& visit) const {
            if (group) for (const auto* command : *group)
                if (!protectedOnly || command->PreventCombinationOverride(key)) visit(command);
        }
        explicit operator bool() const noexcept { return bool(group); }
    };
private:
    std::vector<Entry> entries;
    std::unordered_map<const Command*, size_t> positions;
    std::unordered_map<int, Snapshot> groups;
    static bool NameBefore(const Command* a,const Command* b) {
        // A second query can overwrite the first command's scratch name.
        const std::string left(a->Get_Unique_Name());
        return left < b->Get_Unique_Name();
    }
    void Erase_Entry(const Command* command) {
        const auto found=positions.find(command);
        const size_t slot=found->second;
        positions.erase(found);
        if (slot+1!=entries.size()) {
            entries[slot]=entries.back();
            positions[entries[slot].command]=slot;
        }
        entries.pop_back();
    }
public:
    int Count() const noexcept { return int(entries.size()); }
    const Command* Fetch_By_Position(int index) const { return entries.at(index).command; }
    int Fetch_ID_By_Position(int index) const { return entries.at(index).key; }
    int Key(const Command* command) const {
        const auto found=positions.find(command);
        return found==positions.end() ? 0 : entries[found->second].key;
    }
    Snapshot At(int key) const {
        const auto found=groups.find(key);
        return found==groups.end() ? Snapshot{} : found->second;
    }
    bool Is_Present(int key) const { return groups.contains(key); }
    const Command* operator[](int key) const {
        const auto group=At(key);
        return group && !group->empty() ? group->front() : nullptr;
    }
    void Clear() { groups.clear(); positions.clear(); entries.clear(); }
    void Swap(Bindings& other) noexcept {
        groups.swap(other.groups); positions.swap(other.positions); entries.swap(other.entries);
    }
    bool Remove_Command(const Command* command) {
        const auto found=positions.find(command);
        if (found==positions.end()) return false;
        const int key=entries[found->second].key;
        auto next=std::make_shared<Group>(*groups.at(key));
        std::erase(*next,command);
        if (next->empty()) groups.erase(key); else groups[key]=std::move(next);
        Erase_Entry(command);
        return true;
    }
    bool Remove_Index(int key) {
        const auto held=At(key);
        if (!held) return false;
        for (const auto* command : *held) Erase_Entry(command);
        groups.erase(key);
        return true;
    }
    void Replace(const std::vector<Entry>& values) {
        Bindings next;
        std::unordered_map<int,std::shared_ptr<Group>> staging;
        next.entries.reserve(values.size());
        next.positions.reserve(values.size());
        for (const auto& entry : values) {
            if (!entry.command || !entry.key || next.positions.contains(entry.command)) continue;
            next.positions.emplace(entry.command,next.entries.size());
            next.entries.push_back(entry);
            auto& group=staging[entry.key];
            if (!group) group=std::make_shared<Group>();
            group->push_back(entry.command);
        }
        for (auto& [key,group] : staging) {
            std::sort(group->begin(),group->end(),NameBefore);
            next.groups.emplace(key,std::move(group));
        }
        entries.swap(next.entries);
        positions.swap(next.positions);
        groups.swap(next.groups);
    }
    bool Add_Index(int key,const Command* command) {
        if (!command || !key) return false;
        if (Key(command)==key) return true;
        Remove_Command(command);
        const auto previous=At(key);
        auto next=previous ? std::make_shared<Group>(*previous) : std::make_shared<Group>();
        const auto place=std::lower_bound(next->begin(),next->end(),command,NameBefore);
        next->insert(place,command);
        positions.emplace(command,entries.size());
        entries.push_back({key,command});
        groups[key]=std::move(next);
        return true;
    }
    Match Resolve(int key,int plain) const {
        if (key!=plain) {
            if (auto group=At(plain)) {
                for (const auto* command : *group)
                    if (command->PreventCombinationOverride(key)) return {std::move(group),key,true};
            }
        }
        return {At(key),key,false};
    }
    bool Resolves(const Command* command,int key,int plain) const {
        bool found=false;
        Resolve(key,plain).Each([&](const Command* candidate) { found|=candidate==command; });
        return found;
    }
};
}
