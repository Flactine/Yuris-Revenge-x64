// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstddef>
#include <cstdint>
#include <iterator>
#include <list>
#include <map>
#include <new>
#include <utility>

namespace YR::Spawn::Replay {
template<class T>
class KeyframeCache {
    struct Key {
        int seat;
        int frame;
        std::uint64_t bytes;
    };

    struct Entry {
        Entry(T&& v, typename std::list<Key>::iterator pos)
            : value(std::move(v)), orderIt(pos)
        {
        }

        T value;
        typename std::list<Key>::iterator orderIt;
    };

    using MapKey = std::pair<int, int>;
    using EntryMap = std::map<MapKey, Entry>;
    static constexpr std::size_t kMaxEntries = 128;

public:
    KeyframeCache() = default;

    KeyframeCache(const KeyframeCache&) = delete;
    KeyframeCache& operator=(const KeyframeCache&) = delete;
    KeyframeCache(KeyframeCache&&) = delete;
    KeyframeCache& operator=(KeyframeCache&&) = delete;

    void Reset(std::uint64_t byteLimit)
    {
        entries_.clear();
        order_.clear();
        bytes_ = 0;
        byteLimit_ = byteLimit;
    }

    bool Insert(int seat, int frame, std::uint64_t bytes, T&& value) try
    {
        if (seat < -1 || seat > 7 || frame <= 0 || bytes == 0 ||
            byteLimit_ == 0 || bytes > byteLimit_)
        {
            return false;
        }

        const MapKey key{seat, frame};
        if (entries_.find(key) != entries_.end())
            return false;

        const auto orderIt = order_.insert(order_.end(), Key{seat, frame, bytes});
        try {
            entries_.try_emplace(key, std::move(value), orderIt);
        } catch (...) {
            order_.erase(orderIt);
            throw;
        }

        // Allocate before eviction so a failed insertion leaves old frames intact.
        // The new item fits alone, so it can never be the victim.
        while (order_.size() > kMaxEntries || bytes_ > byteLimit_ - bytes) {
            const auto& oldest = order_.front();
            Erase(oldest.seat, oldest.frame);
        }
        bytes_ += bytes;
        return true;
    } catch (const std::bad_alloc&) {
        // A cache miss must not abort playback on allocation failure.
        return false;
    }

    // Prefer a manual bookmark at the same frame. Never restore another
    // seat's shroud, sidebar, or selection state.
    const T* Best(int seat, int target, int bookmarkFrame, const T* bookmark) const
    {
        const auto it = entries_.upper_bound(MapKey{seat, target});
        const T* best = bookmarkFrame > 0 && bookmarkFrame <= target ? bookmark : nullptr;
        if (it == entries_.begin()) return best;
        const auto& [key, entry] = *std::prev(it);
        return key.first == seat && (!best || key.second > bookmarkFrame) ? &entry.value : best;
    }

    bool Contains(int seat, int frame) const
    {
        return entries_.find(MapKey{seat, frame}) != entries_.end();
    }

    void Erase(int seat, int frame)
    {
        auto it = entries_.find(MapKey{seat, frame});
        if (it == entries_.end())
            return;

        const auto orderIt = it->second.orderIt;
        bytes_ -= orderIt->bytes;
        order_.erase(orderIt);
        entries_.erase(it);
    }

    std::uint64_t Limit() const { return byteLimit_; }
    std::uint64_t Bytes() const { return bytes_; }

    std::size_t Size() const { return order_.size(); }

private:
    std::list<Key> order_;
    EntryMap entries_;
    std::uint64_t bytes_ = 0;
    std::uint64_t byteLimit_ = 0;
};
}
