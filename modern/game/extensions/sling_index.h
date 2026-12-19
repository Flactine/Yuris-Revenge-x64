// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <array>
#include <cstdint>
#include <unordered_map>
#include <vector>

namespace GameExtensions::Transport {
// Clamp off-map sling points to edge bins; exact distance remains authoritative.
constexpr int SlingAxis(std::int64_t lepton) noexcept {
    return lepton<0 ? 0 : lepton/4096>31 ? 31 : int(lepton/4096);
}
constexpr int SlingBin(int x,int y) noexcept { return SlingAxis(x)+32*SlingAxis(y); }
class SlingIndex {
    struct Entry { int bin; unsigned slot; };
    std::array<std::vector<int>,1024> bins;
    std::unordered_map<int,Entry> entries;
    void Remove(Entry entry) {
        auto& bin=bins[entry.bin];
        const int last=bin.back();
        bin[entry.slot]=last;
        entries.find(last)->second.slot=entry.slot;
        bin.pop_back();
    }
public:
    void Erase(int id) {
        const auto found=entries.find(id);
        if (found==entries.end()) return;
        Remove(found->second);
        entries.erase(found);
    }
    void Set(int id,int bin) {
        if (id<0 || unsigned(bin)>=bins.size()) return;
        const auto found=entries.find(id);
        if (found!=entries.end() && found->second.bin==bin) return;
        auto& target=bins[bin];
        const Entry next{bin,unsigned(target.size())};
        // Finish any allocation before publishing a new reverse slot.
        if (target.size()==target.capacity()) target.reserve(target.empty()?4:target.size()*2);
        if (found!=entries.end()) {
            Remove(found->second);
            found->second=next;
        } else entries.emplace(id,next);
        target.push_back(id);
    }
    const std::vector<int>& At(int bin) const { return bins[bin]; }
    bool Empty() const noexcept { return entries.empty(); }
    void Clear() {
        // Scenario/rules reset only: release all 1024 bin high-water capacities;
        // retaining emptied bins would carry peak memory across games and restores.
        for (auto& bin:bins) std::vector<int>().swap(bin);
        entries.clear();
    }
};
}
