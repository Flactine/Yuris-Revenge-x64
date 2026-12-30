// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <array>
#include <memory>
#include <unordered_map>
#include <vector>

namespace YR::ECS {
// Simulation-thread flyweights keyed by TypeKey::UnscoredIndex(). These
// belong to a rules session, never an individual object's save image.
// Configure is the only allocating path. A missing row reads as empty.
template<class T> class TypeComponents {
    static constexpr unsigned Width = 64, FastKeys = 65536;
    using Page = std::array<T, Width>;
    std::vector<std::unique_ptr<Page>> pages;
    // Configure accepts sparse IDs up to INT_MAX. Never grow the directory
    // in proportion to a mod's largest untrusted index.
    std::unordered_map<int, T> overflow;
public:
    const T* Find(int key) const noexcept {
        if (key < 0) return nullptr;
        const unsigned page = unsigned(key) / Width;
        if (page < pages.size()) {
            const auto* p = pages[page].get();
            return p ? &(*p)[unsigned(key) % Width] : nullptr;
        }
        if (unsigned(key) < FastKeys) return nullptr;
        const auto it = overflow.find(key);
        return it == overflow.end() ? nullptr : &it->second;
    }
    T* Find(int key) noexcept {
        return const_cast<T*>(static_cast<const TypeComponents&>(*this).Find(key));
    }
    // Only called with validated non-negative keys from the binding scope.
    T& Ensure(unsigned key) {
        if (key >= FastKeys) return overflow[int(key)];
        const auto page = key / Width;
        if (page >= pages.size()) pages.resize(page + 1);
        if (!pages[page]) pages[page] = std::make_unique<Page>();
        return (*pages[page])[key % Width];
    }
    void Erase(int key) noexcept {
        if (key < 0) return;
        if (unsigned(key) >= FastKeys) overflow.erase(key);
        else if (auto* entry = Find(key)) *entry = {};
    }
    void Clear() noexcept {
        pages.clear();
        overflow.clear();
    }
};
} // namespace YR::ECS
